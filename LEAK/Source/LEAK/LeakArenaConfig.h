#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "LeakArenaConfig.generated.h"

UENUM()
enum class ELeakEnemy : uint8 { Slug, Hound, Defender };

USTRUCT()
struct FLeakEnemyStats
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() double BodyRadius = 22;
	UPROPERTY() float Health = 1;
	UPROPERTY() double Speed = 0;
	UPROPERTY() float ContactDamage = 0;
	UPROPERTY() float PhysicalMultiplier = 1;
	UPROPERTY() float ArtsMultiplier = 1;
	UPROPERTY() int32 Experience = 1;
	UPROPERTY() bool bDropsChest = false;
	UPROPERTY() bool bShowHealth = false;
	UPROPERTY() FString Skeleton;
	UPROPERTY() FString MoveAnimation;
	UPROPERTY() FString DeathAnimation;
};

UCLASS(Config=LeakArena, DefaultConfig)
class ULeakArenaConfig : public UObject
{
	GENERATED_BODY()

public:
	static const ULeakArenaConfig& Get() { return *GetDefault<ULeakArenaConfig>(); }
	const FLeakEnemyStats& Enemy(ELeakEnemy Kind) const
	{
		if (Kind == ELeakEnemy::Hound) return Hound;
		if (Kind == ELeakEnemy::Defender) return Defender;
		return Slug;
	}

	UPROPERTY(Config) float PlayerHealth;
	UPROPERTY(Config) double MoveSpeed;
	UPROPERTY(Config) double PlayerBodyRadius;
	UPROPERTY(Config) FString PlayerSkeleton;
	UPROPERTY(Config) FString PlayerAtlas;
	UPROPERTY(Config) double ExperiencePickupSeconds;
	UPROPERTY(Config) int32 FirstLevelXP;
	UPROPERTY(Config) int32 XPPerLevel;
	UPROPERTY(Config) double ContactRadius;
	UPROPERTY(Config) double ProjectileHitRadius;
	UPROPERTY(Config) double ChestPickupRadius;
	UPROPERTY(Config) int32 DefaultSeed;
	UPROPERTY(Config) FLeakEnemyStats Slug;
	UPROPERTY(Config) FLeakEnemyStats Hound;
	UPROPERTY(Config) FLeakEnemyStats Defender;
};
