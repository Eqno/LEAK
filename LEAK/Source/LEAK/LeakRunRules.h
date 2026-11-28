#pragma once

#include "LeakArenaConfig.h"
#include "LeakItemConfig.h"
#include "LeakRunRules.generated.h"

UENUM()
enum class ELeakEntryPattern : uint8 { Surround, Front, AlternateSides, AllSides, Pincer };

USTRUCT()
struct FLeakWave
{
	GENERATED_BODY()

	UPROPERTY() double Start = 0;
	UPROPERTY() double Interval = 1;
	UPROPERTY() int32 Batch = 1;
	UPROPERTY() ELeakEntryPattern Pattern = ELeakEntryPattern::Surround;
	UPROPERTY() ELeakEnemy Enemy = ELeakEnemy::Slug;
	UPROPERTY() ELeakEnemy Reinforcement = ELeakEnemy::Hound;
	UPROPERTY() int32 ReinforcementEvery = 0;
	UPROPERTY() int32 FlankEvery = 0;
	UPROPERTY() FString Name;
};

UCLASS(Config=LeakArena, DefaultConfig)
class ULeakRunRules : public UObject
{
	GENERATED_BODY()

public:
	bool IsPlayable() const
	{
		if (!ensureMsgf(Duration > 0 && Slots >= 0 && EnemyLimit > 0 && !Waves.IsEmpty()
			&& (!bEliteChests || EliteInterval > 0), TEXT("Invalid mode settings for %s in DefaultLeakArena.ini"), *GetName())) return false;
		double PreviousStart = -1.;
		for (const FLeakWave& Wave : Waves)
		{
			if (!ensureMsgf(Wave.Start >= 0 && Wave.Start > PreviousStart && Wave.Interval > 0 && Wave.Batch >= 0,
				TEXT("Invalid wave '%s' in DefaultLeakArena.ini: check Start order, Interval and Batch"), *Wave.Name)) return false;
			PreviousStart = Wave.Start;
		}
		return true;
	}

	UPROPERTY(Config) FString DisplayName;
	UPROPERTY(Config) double Duration;
	UPROPERTY(Config) int32 Slots;
	UPROPERTY(Config) int32 EnemyLimit;
	UPROPERTY(Config) bool bEliteChests;
	UPROPERTY(Config) TArray<ELeakUpgrade> StartingItems;
	UPROPERTY(Config) TArray<ELeakUpgrade> FirstOffer;
	UPROPERTY(Config) TArray<FLeakWave> Waves;
	UPROPERTY(Config) ELeakEnemy EliteEnemy;
	UPROPERTY(Config) double FirstEliteTime;
	UPROPERTY(Config) double EliteInterval;
};

UCLASS()
class ULeakSliceRules : public ULeakRunRules
{
	GENERATED_BODY()
};

UCLASS()
class ULeakFullRules : public ULeakRunRules
{
	GENERATED_BODY()
};

inline const ULeakRunRules& LeakRunRules(bool bFull)
{
	if (bFull) return *GetDefault<ULeakFullRules>();
	return *GetDefault<ULeakSliceRules>();
}
