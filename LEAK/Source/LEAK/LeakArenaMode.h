#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "LeakCombatComponent.h"
#include "Mass/EntityHandle.h"
#include "MassEntityQuery.h"
#include "LeakArenaMode.generated.h"

class ULeakSnowfieldComponent;
class USpineAtlasAsset;
class USpineSkeletonDataAsset;
class UStaticMesh;
class UStaticMeshComponent;
class ULineBatchComponent;
class UMaterialInterface;
class ULeakArenaWidget;
class USpineSkeletonAnimationComponent;
class USpineSkeletonRendererComponent;

enum class ELeakRunState : uint8 { Combat, Supply, Victory, Defeat };

USTRUCT()
struct FLeakSlugFragment : public FMassFragment
{
	GENERATED_BODY()

	FVector Position = FVector::ZeroVector;
	float Health = 24.f;
	double SlowUntil = 0.;
	int32 LastHeatWave = INDEX_NONE;
	int32 LastDetonationWave = INDEX_NONE;
	int32 VisualIndex = INDEX_NONE;
};

UCLASS()
class ALeakArenaPawn : public APawn
{
	GENERATED_BODY()

public:
	ALeakArenaPawn();
	virtual void BeginPlay() override;
	void Move(const FVector& Direction, double Step);
	void InterpolateMovement(double Alpha);
	void PlaySlash(const FVector& Direction);
	void AddContactShadow(UStaticMesh* Plane, UMaterialInterface* Material);
	void UpdateHurtTint(double Now);
	void SetRunAnimationState(ELeakRunState State);
	FVector Facing = FVector::ForwardVector;
	UPROPERTY()
	TObjectPtr<ULeakCombatComponent> Combat;

private:
	float SpriteScaleForDirection(const FVector& Direction, float PreviousScale) const;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	FVector LastStepDisplacement = FVector::ZeroVector;
	UPROPERTY()
	TObjectPtr<USpineSkeletonAnimationComponent> Animation;
	UPROPERTY()
	TObjectPtr<USpineSkeletonRendererComponent> Sprite;
	bool bSpineReady = false;
	double StridePhase = 0.;
	float MovementScaleX = 1.f;
	double SlashFacingRemaining = 0.;
};

struct FLeakFireShot
{
	FVector Position;
	FVector Direction;
	double RemainingRange;
};

struct FLeakFlash
{
	FVector Position;
	double Expires;
};

struct FLeakBolt
{
	FVector Position;
	FVector Direction;
	double RemainingRange;
	int32 RemainingHits;
	float Damage;
	TSet<FMassEntityHandle> Hit;
};

struct FLeakSlugVisual
{
	// The arena owns these components until the death animation ends.
	USpineSkeletonAnimationComponent* Animation = nullptr;
	USpineSkeletonRendererComponent* Renderer = nullptr;
	UStaticMeshComponent* Shadow = nullptr;
	FVector GroundPosition = FVector::ZeroVector;
	FVector HitDirection = FVector::ZeroVector;
	double HitTime = -1.;
	float FacingSign = 1.f;
	double ClipStart = 0.;
	bool bDying = false;
};

UCLASS()
class ALeakArenaMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALeakArenaMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	const ULeakSnowfieldComponent* GetSnowfield() const { return Snowfield; }

	void ChooseUpgrade(int32 Slot);
	void RestartRun();
	ELeakRunState State() const { return RunState; }
	double Time() const { return Elapsed; }
	int32 KillCount() const { return Kills; }
#if !UE_BUILD_SHIPPING
	void QueueDeveloperSpawns(int32 Count);
	bool IsDeveloperPanelOpen() const { return bDeveloperPanelOpen; }
	int32 LivingEnemyCount() const { return LivingSlugs; }
	int32 PendingEnemyCount() const { return PendingDeveloperSpawns; }
#endif
	const TArray<ELeakUpgrade>& Choices() const { return Offers; }
	static constexpr double Duration = 90.;

private:
	friend class FLeakSnowfieldRoundTripTest;
	void Simulate(ALeakArenaPawn& Pawn, const FVector& Movement, double Step);
	void SpawnGroup(FMassEntityManager& Manager, const FVector& PlayerPosition);
	void SpawnSlug(FMassEntityManager& Manager, FVector Position);
	void UpdateInputMode();
#if !UE_BUILD_SHIPPING
	void SpawnDeveloperBatch(const APlayerController& Controller);
	bool bDeveloperPanelOpen = false;
	int32 PendingDeveloperSpawns = 0;
#endif
	void AdvanceShots(FMassExecutionContext& Context, ULeakCombatComponent& Combat, double Step);
	void AdvanceBolts(FMassEntityManager& Manager, FMassExecutionContext& Context, double Step);
	void DetonateEmbers(FMassExecutionContext& Context, ULeakCombatComponent& Combat);
	void DamageSlug(FLeakSlugFragment& Slug, float Damage, const FVector& Source);
	void ResolveDeaths(FMassEntityManager& Manager, FMassExecutionContext& Context);
	int32 CreateSlugVisual(double Phase, const FVector& GroundPosition);
	void UpdateSlugVisuals();
	void UpdateSlashTrail();
	void CheckSupply(const ULeakCombatComponent& Combat);
	void ChangeState(ELeakRunState NewState);
	void DrawField(const ALeakArenaPawn& Pawn) const;

	UPROPERTY()
	TObjectPtr<ULeakSnowfieldComponent> Snowfield;
	UPROPERTY()
	TObjectPtr<USpineSkeletonDataAsset> SlugSkeleton;
	UPROPERTY()
	TObjectPtr<USpineAtlasAsset> SlugAtlas;
	UPROPERTY()
	TObjectPtr<ULeakArenaWidget> Widget;
	UPROPERTY()
	TObjectPtr<ULineBatchComponent> SlashTrail;
	UPROPERTY()
	TObjectPtr<UStaticMesh> ShadowPlane;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> ShadowMaterial;

	FMassEntityQuery SlugQuery;
	FMassArchetypeHandle SlugArchetype;
	ELeakRunState RunState = ELeakRunState::Combat;
	TArray<ELeakUpgrade> Offers;
	FRandomStream SupplyRandom;
	bool bSupplyExhausted = false;
	TArray<FVector> ExperienceDrops;
	TArray<FLeakFireShot> Shots;
	TArray<FLeakBolt> Bolts;
	TArray<FLeakFlash> Blasts;
	TSparseArray<FLeakSlugVisual> SlugVisuals;
	int32 LivingSlugs = 0;
	float SlugMoveDuration = 0.f;
	float SlugDeathDuration = 0.f;
	FQuat SlugSpriteRotation = FQuat::Identity;
	FVector SlashOrigin = FVector::ZeroVector;
	FVector SlashDirection = FVector::ForwardVector;
	double SlashVisibleUntil = -1.;
	double SlashReach = 0.;
	double SlashHalfAngle = 0.;
	double Elapsed = 0.;
	double Remainder = 0.;
	double NextSpawn = 0.;
	double NextChoiceInput = 0.;
	int32 Kills = 0;
	bool bStarted = false;
	bool bRequestedCast = false;
	bool bRestarting = false;
};
