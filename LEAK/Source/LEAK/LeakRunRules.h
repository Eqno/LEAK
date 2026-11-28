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
	UPROPERTY() FName Enemy = TEXT("Slug");
	UPROPERTY() FName Reinforcement = TEXT("Hound");
	UPROPERTY() int32 ReinforcementEvery = 0;
	UPROPERTY() int32 FlankEvery = 0;
	UPROPERTY() FString Name;
};

USTRUCT()
struct FLeakRunRules
{
	GENERATED_BODY()

public:
	bool IsPlayable() const
	{
		if (!ensureMsgf(Duration > 0 && Slots >= 0 && EnemyLimit > 0 && !Waves.IsEmpty()
			&& (!bEliteChests || (EliteInterval > 0 && ULeakArenaConfig::Get().EnemyIndex(EliteEnemy) != INDEX_NONE)), TEXT("Invalid mode settings for %s in DefaultLeakArena.ini"), *Id.ToString())) return false;
		double PreviousStart = -1.;
		for (const FLeakWave& Wave : Waves)
		{
			if (!ensureMsgf(ULeakArenaConfig::Get().EnemyIndex(Wave.Enemy) != INDEX_NONE
				&& (Wave.ReinforcementEvery <= 0 || ULeakArenaConfig::Get().EnemyIndex(Wave.Reinforcement) != INDEX_NONE)
				&& Wave.Start >= 0 && Wave.Start > PreviousStart && Wave.Interval > 0 && Wave.Batch >= 0,
				TEXT("Invalid wave '%s' in DefaultLeakArena.ini: check Start order, Interval and Batch"), *Wave.Name)) return false;
			PreviousStart = Wave.Start;
		}
		return true;
	}

	UPROPERTY() FName Id;
	UPROPERTY() FString MenuLabel;
	UPROPERTY() bool bSeeded = false;
	UPROPERTY() bool bLogRun = false;
	UPROPERTY() int32 DamageBonusPercent = 0;
	UPROPERTY() FString DisplayName;
	UPROPERTY() double Duration = 0.;
	UPROPERTY() int32 Slots = 0;
	UPROPERTY() int32 EnemyLimit = 0;
	UPROPERTY() bool bEliteChests = false;
	UPROPERTY() TArray<FName> StartingItems;
	UPROPERTY() TArray<FName> FirstOffer;
	UPROPERTY() TArray<FLeakWave> Waves;
	UPROPERTY() FName EliteEnemy;
	UPROPERTY() double FirstEliteTime = 0.;
	UPROPERTY() double EliteInterval = 0.;
};

UCLASS(Config=LeakArena, DefaultConfig)
class ULeakRunConfig : public UObject
{
	GENERATED_BODY()

public:
	static const ULeakRunConfig& Get() { return *GetDefault<ULeakRunConfig>(); }
	const FLeakRunRules* Find(FName Id) const
	{
		return Modes.FindByPredicate([Id](const FLeakRunRules& Mode) { return Mode.Id == Id; });
	}

	UPROPERTY(Config) FName DefaultMode;
	UPROPERTY(Config) TArray<FLeakRunRules> Modes;
};
