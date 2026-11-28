#include "LeakSnowfieldComponent.h"

#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileMapComponent.h"
#include "PaperTileSet.h"
#include "SceneView.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
constexpr int32 ChunkSide = 8;
constexpr double TileCm = 256.;
constexpr double GroundZ = -4.;

bool IsSnowTrail(int32 X, int32 Y)
{
	const double MainTrailY = 2.5 * FMath::Sin(X * 0.33) + X * 0.22;
	const double BranchX = 0.45 * Y + FMath::Sin(Y * 0.45);
	return FMath::Abs(Y - MainTrailY) < 1.3 || (Y > 0 && FMath::Abs(X - BranchX) < 1.1);
}

int32 GroundTile(int32 X, int32 Y)
{
	// Neighbouring chunks sample the same two corners along their shared edge.
	const int32 Corners = int32(IsSnowTrail(X, Y)) | (int32(IsSnowTrail(X + 1, Y)) << 1)
		| (int32(IsSnowTrail(X + 1, Y + 1)) << 2) | (int32(IsSnowTrail(X, Y + 1)) << 3);
	if (Corners != 0 && Corners != 15) return Corners;
	FRandomStream Variation(HashCombine(GetTypeHash(X), GetTypeHash(Y)));
	if (Corners == 15) return Variation.RandRange(28, 31);
	if (X == -2 && Y == 1) return 27;
	if (X == 3 && Y == -2) return 26;
	const float Grove = FMath::PerlinNoise2D(FVector2D(X * 0.30 + 0.65, Y * 0.30 - 0.35));
	return Grove > 0.12f ? Variation.RandRange(22, 25) : Variation.RandRange(16, 21);
}

FIntPoint GroundChunk(const FVector& World)
{
	// Tile (0, 0) is centred on the origin. Columns follow +Y and rows follow -X.
	return FIntPoint(FMath::FloorToInt((World.Y / TileCm + 0.5) / ChunkSide),
		FMath::FloorToInt((-World.X / TileCm + 0.5) / ChunkSide));
}
}

ULeakSnowfieldComponent::ULeakSnowfieldComponent()
{
	static ConstructorHelpers::FObjectFinder<UPaperTileSet> GroundSet(
		TEXT("/Game/Maps/SamiSnowfield/TS_SamiGround.TS_SamiGround"));
	Tiles = GroundSet.Object;
}

bool ULeakSnowfieldComponent::HasGround() const
{
	return Tiles && Tiles->GetTileCount() == 32;
}

void ULeakSnowfieldComponent::UpdateView(const APlayerController& Controller, const FVector& PlayerPosition)
{
	if (!HasGround()) return;
	FIntPoint Min = GroundChunk(PlayerPosition);
	FIntPoint Max = Min;
	const ULocalPlayer* LocalPlayer = Controller.GetLocalPlayer();
	FSceneViewProjectionData View;
	if (LocalPlayer && LocalPlayer->ViewportClient && LocalPlayer->ViewportClient->Viewport
		&& LocalPlayer->GetProjectionData(LocalPlayer->ViewportClient->Viewport, View))
	{
		const FIntRect& Rect = View.GetConstrainedViewRect();
		const FMatrix Inverse = View.ComputeViewProjectionMatrix().InverseFast();
		bool bFirstCorner = true;
		for (const int32 X : {Rect.Min.X, Rect.Max.X})
		{
			for (const int32 Y : {Rect.Min.Y, Rect.Max.Y})
			{
				FVector Origin, Direction;
				FSceneView::DeprojectScreenToWorld(FVector2D(X, Y), Rect, Inverse, Origin, Direction);
				if (Direction.Z >= -0.01) continue;
				const FVector Point = Origin + Direction * ((GroundZ - Origin.Z) / Direction.Z);
				const FIntPoint Corner = GroundChunk(Point);
				Min = bFirstCorner ? Corner : Min.ComponentMin(Corner);
				Max = bFirstCorner ? Corner : Max.ComponentMax(Corner);
				bFirstCorner = false;
			}
		}
	}
	// Keep a margin for camera interpolation and for the first frame before a viewport is available.
	const FIntPoint One(1, 1);
	const FIntRect ChunkBounds(Min - One, Max + One + One);
	if (ChunkBounds == PreviousBounds) return;
	PreviousBounds = ChunkBounds;

	for (auto It = VisibleChunks.CreateIterator(); It; ++It)
	{
		if (ChunkBounds.Contains(It.Key())) continue;
		It.Value()->SetVisibility(false);
		SpareChunks.Add(It.Value());
		It.RemoveCurrent();
	}
	for (int32 Y = ChunkBounds.Min.Y; Y < ChunkBounds.Max.Y; ++Y)
	{
		for (int32 X = ChunkBounds.Min.X; X < ChunkBounds.Max.X; ++X)
		{
			const FIntPoint Coordinates(X, Y);
			if (VisibleChunks.Contains(Coordinates)) continue;
			UPaperTileMapComponent* Chunk;
			if (SpareChunks.IsEmpty())
			{
				Chunk = NewObject<UPaperTileMapComponent>(GetOwner());
				Chunk->SetMobility(EComponentMobility::Movable);
				Chunk->SetupAttachment(this);
				Chunk->SetRelativeRotation(FRotationMatrix::MakeFromXZ(FVector::RightVector, FVector::ForwardVector).Rotator());
				Chunk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Chunk->SetCanEverAffectNavigation(false);
				Chunk->SetCastShadow(false);
				GetOwner()->AddInstanceComponent(Chunk);
				const int32 Pixels = Tiles->GetTileSize().X;
				Chunk->CreateNewTileMap(ChunkSide, ChunkSide, Pixels, Pixels, Pixels / TileCm);
			}
			else Chunk = SpareChunks.Pop();
			FillChunk(*Chunk, Coordinates);
			if (!Chunk->IsRegistered()) Chunk->RegisterComponent();
			Chunk->SetVisibility(true);
			VisibleChunks.Add(Coordinates, Chunk);
		}
	}
}

void ULeakSnowfieldComponent::FillChunk(UPaperTileMapComponent& Chunk, FIntPoint Coordinates)
{
	const FIntPoint First = Coordinates * ChunkSide;
	Chunk.SetRelativeLocation(FVector(-First.Y * TileCm, First.X * TileCm, GroundZ));
	auto* Layer = Chunk.TileMap->TileLayers[0].Get();
	FPaperTileInfo Tile;
	Tile.TileSet = Tiles;
	for (int32 Y = 0; Y < ChunkSide; ++Y)
	{
		for (int32 X = 0; X < ChunkSide; ++X)
		{
			Tile.PackedTileIndex = GroundTile(First.X + X, First.Y + Y);
			Layer->SetCell(X, Y, Tile);
		}
	}
	Chunk.MarkRenderStateDirty();
}
