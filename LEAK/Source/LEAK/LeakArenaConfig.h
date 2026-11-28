#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "InputCoreTypes.h"
#include "LeakArenaConfig.generated.h"

USTRUCT(BlueprintType)
struct FLeakEnemyStats
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() FString Name;
	UPROPERTY() double BodyRadius = 22;
	// Ground depth (X) and width (Y) of the contact shadow in cm.
	UPROPERTY(EditAnywhere) FVector2D ShadowSize = FVector2D(26., 54.);
	UPROPERTY() float Health = 1;
	UPROPERTY() double Speed = 0;
	UPROPERTY() float ContactDamage = 0;
	UPROPERTY() float DeathBlastDamage = 0.f;
	UPROPERTY() double DeathBlastRadius = 0.;
	UPROPERTY() double DeathBlastDelay = 0.;
	UPROPERTY() float PhysicalMultiplier = 1;
	UPROPERTY() float ArtsMultiplier = 1;
	UPROPERTY() int32 Experience = 1;
	UPROPERTY() bool bDropsChest = false;
	UPROPERTY() bool bShowHealth = false;
	UPROPERTY(EditAnywhere) FString Skeleton;
	UPROPERTY() FString MoveAnimation;
	UPROPERTY() FString DeathAnimation;
};

UCLASS(Config=LeakArena, DefaultConfig)
class ULeakArenaConfig : public UObject
{
	GENERATED_BODY()

public:
	static const ULeakArenaConfig& Get() { return *GetDefault<ULeakArenaConfig>(); }
	int32 EnemyIndex(FName Id) const
	{
		return Enemies.IndexOfByPredicate([Id](const FLeakEnemyStats& Enemy) { return Enemy.Id == Id; });
	}
	const FLeakEnemyStats& Enemy(FName Id) const
	{
		const int32 Index = EnemyIndex(Id);
		static const FLeakEnemyStats Empty;
		return Enemies.IsValidIndex(Index) ? Enemies[Index] : Empty;
	}

	UPROPERTY(Config) FKey ForwardKey;
	UPROPERTY(Config) FKey LeftKey;
	UPROPERTY(Config) FKey BackKey;
	UPROPERTY(Config) FKey RightKey;
	UPROPERTY(Config) FKey CastKey;
	UPROPERTY(Config) FKey DeveloperKey;
	UPROPERTY(Config) double ChoiceDelay;
	UPROPERTY(Config) FVector CameraOffset;
	UPROPERTY(Config) FRotator CameraRotation;
	UPROPERTY(Config) float CameraWidth;
	UPROPERTY(Config) FString IdleClip;
	UPROPERTY(Config) FString AttackClip;
	UPROPERTY(Config) FString DeathClip;
	UPROPERTY(Config) FString CastBeginClip;
	UPROPERTY(Config) FString CastLoopClip;
	UPROPERTY(Config) FString CastEndClip;
	UPROPERTY(Config) float PlayerHealth;
	UPROPERTY(Config) double MoveSpeed;
	UPROPERTY(Config) double PlayerBodyRadius;
	UPROPERTY(Config, EditAnywhere) FString PlayerSkeleton;
	UPROPERTY(Config) FString PlayerAtlas;
	UPROPERTY(Config) double ExperiencePickupSeconds;
	UPROPERTY(Config) int32 FirstLevelXP;
	UPROPERTY(Config) int32 XPPerLevel;
	UPROPERTY(Config) double ContactRadius;
	UPROPERTY(Config) double ProjectileHitRadius;
	UPROPERTY(Config) double ChestPickupRadius;
	UPROPERTY(Config) int32 DefaultSeed;
	UPROPERTY(Config) FName DefaultEnemy;
	UPROPERTY(Config, EditAnywhere) TArray<FLeakEnemyStats> Enemies;
};
