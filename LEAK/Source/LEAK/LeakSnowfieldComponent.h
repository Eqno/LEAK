#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "LeakSnowfieldComponent.generated.h"

class UPaperTileMapComponent;
class UPaperTileSet;
class UProceduralMeshComponent;

UCLASS()
class ULeakSnowfieldComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	ULeakSnowfieldComponent();
	bool HasGround() const;
	void SetRunSeed(int32 Seed) { ForestSeed = Seed; PreviousBounds = FIntRect(0, 0, 0, 0); }
	const TCHAR* NextMapName() const;
	bool SwitchMap();
	FVector MoveAroundTrees(FVector Start, FVector Delta, double BodyRadius, bool bSteer) const;
	void UpdateView(const APlayerController& Controller, const FVector& PlayerPosition);

private:
	virtual void BeginPlay() override;
	void DrawTrees(const FIntRect& Chunks);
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
