#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "LeakSnowfieldComponent.generated.h"

class UPaperTileMapComponent;
class UPaperTileSet;
struct FLeakGroundLayout;
class UProceduralMeshComponent;

UCLASS()
class ULeakSnowfieldComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	bool HasGround() const;
	void SetRunSeed(int32 Seed) { ForestSeed = Seed; PreviousBounds = FIntRect(0, 0, 0, 0); }
	FString MapName() const;
	FString NextMapName() const;
	bool SwitchMap();
	bool SelectMap(int32 Index);
	int32 CurrentMapIndex() const { return MapIndex; }
	FVector MoveAroundTrees(FVector Start, FVector Delta, double BodyRadius, bool bSteer) const;
	void UpdateView(const APlayerController& Controller, const FVector& PlayerPosition);

private:
	virtual void BeginPlay() override;
	void DrawTrees(const FIntRect& Chunks);
	const FLeakGroundLayout* Layout = nullptr;
	int32 ForestSeed = 0;
	int32 NextMapIndex() const;
	int32 MapIndex = 0;
	int32 TreeVariantCount = 1;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Trees;
	void FillChunk(UPaperTileMapComponent& Chunk, FIntPoint Coordinates);

	UPROPERTY()
	TObjectPtr<UPaperTileSet> Tiles;
	UPROPERTY()
	TMap<FIntPoint, TObjectPtr<UPaperTileMapComponent>> VisibleChunks;
	UPROPERTY()
	TArray<TObjectPtr<UPaperTileMapComponent>> SpareChunks;
	FIntRect PreviousBounds = FIntRect(0, 0, 0, 0);
};
