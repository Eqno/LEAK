#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "LeakMapConfig.generated.h"

USTRUCT()
struct FLeakGroundLandmark
{
	GENERATED_BODY()
	UPROPERTY() FIntPoint Cell = FIntPoint::ZeroValue;
	UPROPERTY() int32 Tile = 0;
};

USTRUCT(BlueprintType)
struct FLeakGroundLayout
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere) FName Id;
	UPROPERTY(EditAnywhere) int32 TilePixels = 128;
	UPROPERTY(EditAnywhere) int32 TilePadding = 0;
	UPROPERTY() TArray<int32> Edges;
	UPROPERTY() TArray<int32> Forest;
	UPROPERTY() TArray<int32> Trail;
	UPROPERTY() TArray<FLeakGroundLandmark> Landmarks;
};

USTRUCT(BlueprintType)
struct FLeakMapTheme
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FName Layout;
	UPROPERTY() FString Name;
	UPROPERTY(EditAnywhere) FString GroundPath;
	UPROPERTY(EditAnywhere) FString SceneryPath;
	UPROPERTY(EditAnywhere) FName BattleMusic;
};

UCLASS(Config=LeakMaps, DefaultConfig)
class ULeakMapConfig : public UObject
{
	GENERATED_BODY()

public:
	static const ULeakMapConfig& Get() { return *GetDefault<ULeakMapConfig>(); }

	UPROPERTY(Config, EditAnywhere) TArray<FLeakMapTheme> Themes;
	UPROPERTY(Config, EditAnywhere) TArray<FLeakGroundLayout> Layouts;
	const FLeakGroundLayout* FindLayout(FName Id) const
	{
		return Layouts.FindByPredicate([Id](const FLeakGroundLayout& Layout) { return Layout.Id == Id; });
	}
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
