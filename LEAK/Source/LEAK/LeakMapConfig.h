#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "LeakMapConfig.generated.h"

USTRUCT()
struct FLeakMapTheme
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() FString GroundPath;
	UPROPERTY() FString SceneryPath;
};

UCLASS(Config=LeakMaps, DefaultConfig)
class ULeakMapConfig : public UObject
{
	GENERATED_BODY()

public:
	static const ULeakMapConfig& Get() { return *GetDefault<ULeakMapConfig>(); }

	UPROPERTY(Config) TArray<FLeakMapTheme> Themes;
	UPROPERTY(Config) int32 DefaultMapIndex;
	UPROPERTY(Config) int32 ChunkSide;
	UPROPERTY(Config) int32 TreeCellTiles;
	UPROPERTY(Config) double TileCm;
	UPROPERTY(Config) double GroundZ;
	UPROPERTY(Config) double TrunkRadius;
	UPROPERTY(Config) double TreeProbability;
	UPROPERTY(Config) double TreeInset;
	UPROPERTY(Config) double SpawnClearingRadius;
	UPROPERTY(Config) double TreeMinHeight;
	UPROPERTY(Config) double TreeMaxHeight;
	UPROPERTY(Config) double SingleTreeHeight;
	UPROPERTY(Config) double SingleTreeHalfWidth;
	UPROPERTY(Config) double TrailAmplitude;
	UPROPERTY(Config) double TrailFrequency;
	UPROPERTY(Config) double TrailSlope;
	UPROPERTY(Config) double TrailWidth;
	UPROPERTY(Config) double BranchSlope;
	UPROPERTY(Config) double BranchFrequency;
	UPROPERTY(Config) double BranchWidth;
};
