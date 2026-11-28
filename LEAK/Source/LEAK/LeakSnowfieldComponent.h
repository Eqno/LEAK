#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "LeakSnowfieldComponent.generated.h"

class UPaperTileMapComponent;
class UPaperTileSet;

UCLASS()
class ULeakSnowfieldComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	ULeakSnowfieldComponent();
	bool HasGround() const;
	void UpdateView(const APlayerController& Controller, const FVector& PlayerPosition);

private:
	void FillChunk(UPaperTileMapComponent& Chunk, FIntPoint Coordinates);

	UPROPERTY()
	TObjectPtr<UPaperTileSet> Tiles;
	UPROPERTY()
	TMap<FIntPoint, TObjectPtr<UPaperTileMapComponent>> VisibleChunks;
	UPROPERTY()
	TArray<TObjectPtr<UPaperTileMapComponent>> SpareChunks;
	FIntRect PreviousBounds = FIntRect(0, 0, 0, 0);
};
