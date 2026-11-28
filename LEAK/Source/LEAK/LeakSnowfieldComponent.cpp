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
#include "LeakMapConfig.h"

namespace
{
int32 GetTreeVariantCount(const UTexture2D& Atlas)
{
	// The atlas contains one row of square cells. Render dimensions can belong to a placeholder during compilation.
	const FIntPoint Size = Atlas.GetImportedSize();
	return Size.Y > 0 ? FMath::Max(1, Size.X / Size.Y) : 1;
}

bool IsSnowTrail(const ULeakMapConfig& Map, int32 X, int32 Y)
{
	const double MainTrailY = Map.TrailAmplitude * FMath::Sin(X * Map.TrailFrequency) + X * Map.TrailSlope;
	const double BranchX = Map.BranchSlope * Y + FMath::Sin(Y * Map.BranchFrequency);
	return FMath::Abs(Y - MainTrailY) < Map.TrailWidth || (Y > 0 && FMath::Abs(X - BranchX) < Map.BranchWidth);
}

int32 GroundTile(const ULeakMapConfig& Map, const FLeakGroundLayout& Layout, int32 X, int32 Y)
{
	// Neighbouring chunks sample the same two corners along their shared edge.
	const int32 Corners = int32(IsSnowTrail(Map, X, Y)) | (int32(IsSnowTrail(Map, X + 1, Y)) << 1)
		| (int32(IsSnowTrail(Map, X + 1, Y + 1)) << 2) | (int32(IsSnowTrail(Map, X, Y + 1)) << 3);
	if (Corners != 0 && Corners != 15) return Layout.Edges[Corners - 1];
	FRandomStream Variation(HashCombine(GetTypeHash(X), GetTypeHash(Y)));
	if (Corners == 15) return Layout.Trail[Variation.RandRange(0, Layout.Trail.Num() - 1)];
	for (const FLeakGroundLandmark& Landmark : Layout.Landmarks)
		if (Landmark.Cell == FIntPoint(X, Y)) return Landmark.Tile;
	return Layout.Forest[Variation.RandRange(0, Layout.Forest.Num() - 1)];
}

FIntPoint TreeCell(const ULeakMapConfig& Map, const FVector& P)
{
	const double TreeSpacing = Map.TileCm * Map.TreeCellTiles;
	return FIntPoint(FMath::FloorToInt((P.Y + Map.TileCm * 0.5) / TreeSpacing),
		FMath::FloorToInt((-P.X + Map.TileCm * 0.5) / TreeSpacing));
}

bool SampleTree(const ULeakMapConfig& Map, const FLeakGroundLayout& Layout, int32 Seed, FIntPoint Cell, FVector& Root)
{
	FRandomStream Random(HashCombineFast(GetTypeHash(Cell), Seed));
	if (Map.TreeProbability <= 0. || Random.FRand() > Map.TreeProbability) return false;
	const double TreeSpacing = Map.TileCm * Map.TreeCellTiles;
	const double Inset = FMath::Clamp(Map.TreeInset, 0., TreeSpacing * 0.5);
	const double U = Cell.X * TreeSpacing + Random.FRandRange(Inset, TreeSpacing - Inset);
	const double V = Cell.Y * TreeSpacing + Random.FRandRange(Inset, TreeSpacing - Inset);
	Root = FVector(Map.TileCm * 0.5 - V, U - Map.TileCm * 0.5, 0.);
	const int32 Ground = GroundTile(Map, Layout, FMath::FloorToInt(U / Map.TileCm), FMath::FloorToInt(V / Map.TileCm));
	return Root.SizeSquared2D() > FMath::Square(Map.SpawnClearingRadius) && Layout.Forest.Contains(Ground);
}

// Small insets or large actors can touch a tree rooted in an adjacent cell.
bool FindBlockingTree(const ULeakMapConfig& Map, const FLeakGroundLayout& Layout, int32 Seed, const FVector& Start, const FVector& End,
	double Radius, FVector& Root)
{
	const double Inset = FMath::Clamp(Map.TreeInset, 0., Map.TileCm * Map.TreeCellTiles * 0.5);
	if (Inset >= Radius + FVector::Dist2D(Start, End))
		return SampleTree(Map, Layout, Seed, TreeCell(Map, End), Root);

	const FVector Pad(Radius, Radius, 0.);
	const FVector Lo = Start.ComponentMin(End) - Pad;
	const FVector Hi = Start.ComponentMax(End) + Pad;
	const FIntPoint Min = TreeCell(Map, FVector(Hi.X, Lo.Y, 0.));
	const FIntPoint Max = TreeCell(Map, FVector(Lo.X, Hi.Y, 0.));
	double Nearest = TNumericLimits<double>::Max();
	for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
	{
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			FVector Candidate;
			if (!SampleTree(Map, Layout, Seed, FIntPoint(X, Y), Candidate)) continue;
			Candidate.Z = Start.Z;
			const FVector Closest = Start.Equals(End) ? Start : FMath::ClosestPointOnSegment(Candidate, Start, End);
			const double Distance = FVector::DistSquared2D(Candidate, Start);
			if (Distance < Nearest && FVector::DistSquared2D(Candidate, Closest) < FMath::Square(Radius))
			{
				Nearest = Distance;
				Root = Candidate;
			}
		}
	}
	return Nearest < TNumericLimits<double>::Max();
}

bool FitsTileSet(const UPaperTileSet* Tiles, const FLeakGroundLayout* Layout)
{
	if (!Tiles || !Layout || Layout->TilePixels <= 0 || Tiles->GetTileSize() != FIntPoint(Layout->TilePixels, Layout->TilePixels)
		|| Layout->Edges.Num() != 14 || Layout->Forest.IsEmpty() || Layout->Trail.IsEmpty()) return false;
	const int32 Count = Tiles->GetTileCount();
	auto Outside = [Count](int32 Tile) { return Tile < 0 || Tile >= Count; };
	return !Layout->Edges.ContainsByPredicate(Outside) && !Layout->Forest.ContainsByPredicate(Outside)
		&& !Layout->Trail.ContainsByPredicate(Outside)
		&& !Layout->Landmarks.ContainsByPredicate([&](const FLeakGroundLandmark& Entry) { return Outside(Entry.Tile); });
}

FIntPoint GroundChunk(const ULeakMapConfig& Map, const FVector& World)
{
	// Tile (0, 0) is centred on the origin. Columns follow +Y and rows follow -X.
	return FIntPoint(FMath::FloorToInt((World.Y / Map.TileCm + 0.5) / Map.ChunkSide),
		FMath::FloorToInt((-World.X / Map.TileCm + 0.5) / Map.ChunkSide));
}
}

bool ULeakSnowfieldComponent::HasGround() const
{
	return Tiles && Layout;
}

void ULeakSnowfieldComponent::BeginPlay()
{
	Super::BeginPlay();
	ForestSeed = FMath::Rand();
	const auto& Map = ULeakMapConfig::Get();
	if (!ensureMsgf(!Map.Themes.IsEmpty() && Map.TileCm > 0 && Map.ChunkSide > 0 && Map.TreeCellTiles > 0,
		TEXT("Check Themes, TileCm, ChunkSide and TreeCellTiles in DefaultLeakMaps.ini"))) return;
	MapIndex = FMath::Clamp(Map.DefaultMapIndex, 0, Map.Themes.Num() - 1);
	Tiles = LoadObject<UPaperTileSet>(nullptr, *Map.Themes[MapIndex].GroundPath);
	Layout = Map.FindLayout(Map.Themes[MapIndex].Layout);
	if (!FitsTileSet(Tiles, Layout)) { Layout = nullptr; return; }
	auto* Texture = LoadObject<UTexture2D>(nullptr, *Map.Themes[MapIndex].SceneryPath);
	auto* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Paper2D/MaskedUnlitSpriteMaterial.MaskedUnlitSpriteMaterial"));
	if (!Texture || !Material) return;
	TreeVariantCount = GetTreeVariantCount(*Texture);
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
	const auto& Map = ULeakMapConfig::Get();
	const double CellsPerChunk = double(Map.ChunkSide) / Map.TreeCellTiles;
	for (int32 Y = FMath::FloorToInt(Chunks.Min.Y * CellsPerChunk); Y < Chunks.Max.Y * CellsPerChunk; ++Y)
	{
		for (int32 X = FMath::FloorToInt(Chunks.Min.X * CellsPerChunk); X < Chunks.Max.X * CellsPerChunk; ++X)
		{
			FVector Root;
			if (!SampleTree(Map, *Layout, ForestSeed, FIntPoint(X, Y), Root)) continue;
			FRandomStream Appearance(HashCombineFast(ForestSeed, GetTypeHash(FIntPoint(X, Y))));
			const int32 Variant = Appearance.RandRange(0, TreeVariantCount - 1);
			const double U0 = double(Variant) / TreeVariantCount;
			const double U1 = double(Variant + 1) / TreeVariantCount;
			const double Height = TreeVariantCount > 1 ? Appearance.FRandRange(Map.TreeMinHeight, Map.TreeMaxHeight) : Map.SingleTreeHeight;
			const FVector Right = FVector::RightVector * (TreeVariantCount > 1 ? Height * 0.5 : Map.SingleTreeHalfWidth);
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
	const auto& Themes = ULeakMapConfig::Get().Themes;
	return Themes.IsEmpty() ? INDEX_NONE : (MapIndex + 1) % Themes.Num();
}

FString ULeakSnowfieldComponent::MapName() const
{
	const auto& Themes = ULeakMapConfig::Get().Themes;
	return Themes.IsValidIndex(MapIndex) ? Themes[MapIndex].Name : FString();
}

FString ULeakSnowfieldComponent::NextMapName() const
{
	const auto& Themes = ULeakMapConfig::Get().Themes;
	const int32 Next = NextMapIndex();
	return Themes.IsValidIndex(Next) ? Themes[Next].Name : FString();
}

bool ULeakSnowfieldComponent::SwitchMap()
{
	return SelectMap(NextMapIndex());
}

bool ULeakSnowfieldComponent::SelectMap(int32 Next)
{
	const auto& Themes = ULeakMapConfig::Get().Themes;
	if (!Themes.IsValidIndex(Next)) return false;
	if (Next == MapIndex) return HasGround();
	auto* NextTiles = LoadObject<UPaperTileSet>(nullptr, *Themes[Next].GroundPath);
	auto* Texture = LoadObject<UTexture2D>(nullptr, *Themes[Next].SceneryPath);
	auto* Material = Trees ? Cast<UMaterialInstanceDynamic>(Trees->GetMaterial(0)) : nullptr;
	const auto* NextLayout = ULeakMapConfig::Get().FindLayout(Themes[Next].Layout);
	if (!FitsTileSet(NextTiles, NextLayout)
		|| !Texture || !Material) return false;

	Tiles = NextTiles;
	Layout = NextLayout;
	MapIndex = Next;
	Material->SetTextureParameterValue(TEXT("SpriteTexture"), Texture);
	TreeVariantCount = GetTreeVariantCount(*Texture);
	for (const auto& Pair : VisibleChunks)
		FillChunk(*Pair.Value, Pair.Key);
	if (!PreviousBounds.IsEmpty()) DrawTrees(PreviousBounds);
	return true;
}

FVector ULeakSnowfieldComponent::MoveAroundTrees(FVector Start, FVector Delta, double BodyRadius, bool bSteer) const
{
	if (!Trees) return Start + Delta;
	const auto& Map = ULeakMapConfig::Get();
	const double Radius = Map.TrunkRadius + BodyRadius;
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(Delta.Size2D() / 16.));
	const FVector Step = Delta / Steps;
	for (int32 I = 0; I < Steps; ++I)
	{
		const FVector End = Start + Step;
		FVector Root;
		if (FindBlockingTree(Map, *Layout, ForestSeed, Start, End, Radius, Root))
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
	const auto& Map = ULeakMapConfig::Get();
	FIntPoint Min = GroundChunk(Map, PlayerPosition);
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
				const FVector Point = Origin + Direction * ((Map.GroundZ - Origin.Z) / Direction.Z);
				const FIntPoint Corner = GroundChunk(Map, Point);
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
	const auto& Map = ULeakMapConfig::Get();
	const int32 Pixels = Layout->TilePixels;
	if (!Chunk.TileMap || Chunk.TileMap->TileLayers.IsEmpty() || Chunk.TileMap->TileWidth != Pixels
		|| Chunk.TileMap->MapWidth != Map.ChunkSide || Chunk.TileMap->MapHeight != Map.ChunkSide)
		Chunk.CreateNewTileMap(Map.ChunkSide, Map.ChunkSide, Pixels, Pixels, Pixels / Map.TileCm);
	const FIntPoint First = Coordinates * Map.ChunkSide;
	Chunk.SetRelativeLocation(FVector(-First.Y * Map.TileCm, First.X * Map.TileCm, Map.GroundZ));
	auto* Layer = Chunk.TileMap->TileLayers[0].Get();
	FPaperTileInfo Tile;
	Tile.TileSet = Tiles;
	for (int32 Y = 0; Y < Map.ChunkSide; ++Y)
	{
		for (int32 X = 0; X < Map.ChunkSide; ++X)
		{
			Tile.PackedTileIndex = GroundTile(Map, *Layout, First.X + X, First.Y + Y);
			Layer->SetCell(X, Y, Tile);
		}
	}
	Chunk.MarkRenderStateDirty();
}
