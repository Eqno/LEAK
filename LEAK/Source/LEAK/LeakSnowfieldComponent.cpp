#include "LeakSnowfieldComponent.h"

#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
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

struct FMapTheme
{
	const TCHAR* Name;
	const TCHAR* GroundPath;
	const TCHAR* SceneryPath;
};

constexpr FMapTheme MapThemes[] = {
	{TEXT("萨米雪林"), TEXT("/Game/Maps/SamiSnowfield/TS_SamiGround.TS_SamiGround"), TEXT("/Game/Maps/SamiSnowfield/T_SamiFir.T_SamiFir")},
	{TEXT("界园"), TEXT("/Game/Maps/JieGarden/TS_JieGround.TS_JieGround"), TEXT("/Game/Maps/JieGarden/T_JieScenery.T_JieScenery")},
	{TEXT("黑流树海"), TEXT("/Game/Maps/BlackForest/TS_BlackForestGround.TS_BlackForestGround"), TEXT("/Game/Maps/BlackForest/T_BlackForestScenery.T_BlackForestScenery")}
};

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
	return Variation.RandRange(16, 21);
}

constexpr int32 TreeCellTiles = 2;
constexpr double TreeSpacing = TileCm * TreeCellTiles;
constexpr double TrunkRadius = 28.;

FIntPoint TreeCell(const FVector& P)
{
	return FIntPoint(FMath::FloorToInt((P.Y + TileCm * 0.5) / TreeSpacing),
		FMath::FloorToInt((-P.X + TileCm * 0.5) / TreeSpacing));
}

bool SampleTree(int32 Seed, FIntPoint Cell, FVector& Root)
{
	FRandomStream Random(HashCombineFast(GetTypeHash(Cell), Seed));
	if (Random.FRand() > 0.78f) return false;
	// The inset keeps even the expanded trunk fully inside its own cell.
	const double U = Cell.X * TreeSpacing + Random.FRandRange(90.f, TreeSpacing - 90.f);
	const double V = Cell.Y * TreeSpacing + Random.FRandRange(90.f, TreeSpacing - 90.f);
	Root = FVector(TileCm * 0.5 - V, U - TileCm * 0.5, 0.);
	const int32 Ground = GroundTile(FMath::FloorToInt(U / TileCm), FMath::FloorToInt(V / TileCm));
	return Root.SizeSquared2D() > FMath::Square(350.) && Ground >= 16 && Ground <= 21;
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
	static ConstructorHelpers::FObjectFinder<UPaperTileSet> GroundSet(MapThemes[0].GroundPath);
	Tiles = GroundSet.Object;
}

bool ULeakSnowfieldComponent::HasGround() const
{
	return Tiles && Tiles->GetTileCount() == 32;
}

void ULeakSnowfieldComponent::BeginPlay()
{
	Super::BeginPlay();
	ForestSeed = FMath::Rand();
	if (!HasGround()) return;
	auto* Texture = LoadObject<UTexture2D>(nullptr, MapThemes[MapIndex].SceneryPath);
	auto* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Paper2D/MaskedUnlitSpriteMaterial.MaskedUnlitSpriteMaterial"));
	if (!Texture || !Material) return;
	// The atlas is a single row of square cells. Older imports contain one standalone tree.
	TreeVariantCount = FMath::Max(1, Texture->GetSizeX() / FMath::Max(1, Texture->GetSizeY()));
	Trees = NewObject<UProceduralMeshComponent>(GetOwner());
	Trees->SetupAttachment(this);
	Trees->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Trees->SetCanEverAffectNavigation(false);
	Trees->SetCastShadow(false);
	auto* Ink = UMaterialInstanceDynamic::Create(Material, Trees);
	Ink->SetTextureParameterValue(TEXT("SpriteTexture"), Texture);
	Trees->SetMaterial(0, Ink);
	GetOwner()->AddInstanceComponent(Trees);
	Trees->RegisterComponent();
}

void ULeakSnowfieldComponent::DrawTrees(const FIntRect& Chunks)
{
	if (!Trees) return;
	TArray<FVector> Points;
	TArray<int32> Indices;
	TArray<FVector2D> UVs;
	const int32 CellsPerChunk = ChunkSide / TreeCellTiles;
	for (int32 Y = Chunks.Min.Y * CellsPerChunk; Y < Chunks.Max.Y * CellsPerChunk; ++Y)
	{
		for (int32 X = Chunks.Min.X * CellsPerChunk; X < Chunks.Max.X * CellsPerChunk; ++X)
		{
			FVector Root;
			if (!SampleTree(ForestSeed, FIntPoint(X, Y), Root)) continue;
			FRandomStream Appearance(HashCombineFast(ForestSeed, GetTypeHash(FIntPoint(X, Y))));
			const int32 Variant = Appearance.RandRange(0, TreeVariantCount - 1);
			const double U0 = double(Variant) / TreeVariantCount;
			const double U1 = double(Variant + 1) / TreeVariantCount;
			const double Height = TreeVariantCount > 1 ? Appearance.FRandRange(160.f, 188.f) : 130.;
			const FVector Right = FVector::RightVector * (TreeVariantCount > 1 ? Height * 0.5 : 76.);
			// Paint the tree upright in the arena's fixed pitched view, with the trunk at its collision centre.
			const FVector Top = FVector(0.883, 0., 0.469) * Height;
			const int32 I = Points.Num();
			Points.Append({Root - Right, Root + Right, Root + Right + Top, Root - Right + Top});
			UVs.Append({FVector2D(U0, 1), FVector2D(U1, 1), FVector2D(U1, 0), FVector2D(U0, 0)});
			Indices.Append({I, I + 2, I + 1, I, I + 3, I + 2});
		}
	}
	Trees->CreateMeshSection_LinearColor(0, Points, Indices, {}, UVs, {}, {}, false);
}

int32 ULeakSnowfieldComponent::NextMapIndex() const
{
	return (MapIndex + 1) % UE_ARRAY_COUNT(MapThemes);
}

const TCHAR* ULeakSnowfieldComponent::NextMapName() const
{
	return MapThemes[NextMapIndex()].Name;
}

bool ULeakSnowfieldComponent::SwitchMap()
{
	const int32 Next = NextMapIndex();
	auto* NextTiles = LoadObject<UPaperTileSet>(nullptr, MapThemes[Next].GroundPath);
	auto* Texture = LoadObject<UTexture2D>(nullptr, MapThemes[Next].SceneryPath);
	auto* Material = Trees ? Cast<UMaterialInstanceDynamic>(Trees->GetMaterial(0)) : nullptr;
	if (!NextTiles || NextTiles->GetTileCount() != 32 || NextTiles->GetTileSize() != FIntPoint(128, 128)
		|| !Texture || !Material) return false;

	Tiles = NextTiles;
	MapIndex = Next;
	Material->SetTextureParameterValue(TEXT("SpriteTexture"), Texture);
	TreeVariantCount = FMath::Max(1, Texture->GetSizeX() / FMath::Max(1, Texture->GetSizeY()));
	for (const auto& Pair : VisibleChunks)
		FillChunk(*Pair.Value, Pair.Key);
	if (!PreviousBounds.IsEmpty()) DrawTrees(PreviousBounds);
	return true;
}

FVector ULeakSnowfieldComponent::MoveAroundTrees(FVector Start, FVector Delta, double BodyRadius, bool bSteer) const
{
	if (!Trees) return Start + Delta;
	const double Radius = TrunkRadius + BodyRadius;
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(Delta.Size2D() / 16.));
	const FVector Step = Delta / Steps;
	for (int32 I = 0; I < Steps; ++I)
	{
		const FVector End = Start + Step;
		FVector Root;
		if (SampleTree(ForestSeed, TreeCell(End), Root))
		{
			Root.Z = Start.Z;
			const FVector Closest = Step.IsNearlyZero() ? Start : FMath::ClosestPointOnSegment(Root, Start, End);
			if (FVector::DistSquared2D(Closest, Root) < Radius * Radius)
			{
				// Advance to first contact before sliding the remaining part of this step.
				const FVector Direction = Step.GetSafeNormal2D();
				const FVector Offset = Start - Root;
				const double Along = -FVector::DotProduct(Offset, Direction);
				const double DepthSquared = Radius * Radius - (Offset.SizeSquared2D() - Along * Along);
				const double Contact = FMath::Clamp(Along - FMath::Sqrt(FMath::Max(0., DepthSquared)), 0., Step.Size2D());
				FVector Normal = (Offset + Direction * Contact).GetSafeNormal2D();
				if (Normal.IsNearlyZero()) Normal = FVector::ForwardVector;
				const FVector Tangent(-Normal.Y, Normal.X, 0.);
				const FVector Remaining = Step - Direction * Contact;
				double Slide = FVector::DotProduct(Remaining, Tangent);
				if (bSteer) Slide = Slide < 0. ? -Remaining.Size2D() : Remaining.Size2D();
				const FVector Outward = Normal * FMath::Max(0., FVector::DotProduct(Remaining, Normal));
				Start = Root + Normal * Radius + Tangent * Slide + Outward;
				continue;
			}
		}
		Start = End;
	}
	return Start;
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
	DrawTrees(ChunkBounds);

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
