#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "LeakCombatComponent.h"
#include "LeakRunRules.h"
#include "LeakArenaConfig.h"
#include "Mass/EntityHandle.h"
#include "MassEntityQuery.h"
#include "LeakArenaMode.generated.h"

class ULeakSnowfieldComponent;
class USpineAtlasAsset;
class USpineSkeletonDataAsset;
class UStaticMesh;
class UStaticMeshComponent;
class UProceduralMeshComponent;
class UMaterialInterface;
class ULeakArenaWidget;
class USpineSkeletonAnimationComponent;
class USpineSkeletonRendererComponent;

enum class ELeakRunState : uint8 { SelectMode, Combat, Supply, Chest, Victory, Defeat };

USTRUCT()
struct FLeakSlugFragment : public FMassFragment
{
	GENERATED_BODY()

	FVector Position = FVector::ZeroVector;
	float Health = 0.f;
	ELeakEnemy Kind = ELeakEnemy::Slug;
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
	void PlayCastAnimation(double Duration);
	FVector SkillMarkerLocation() const;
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
	static constexpr double Lifetime = 0.24;
	FVector Position;
	double Expires;
	double Radius;
	bool bBoltHit = false;
};

struct FLeakExperienceDrop
{
	FVector Position;
	int32 Value;
	double PickupTime = -1.;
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
	ELeakEnemy Kind = ELeakEnemy::Slug;
	float MoveDuration = 0.f;
	float DeathDuration = 0.f;
	float HealthFraction = 1.f;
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
	void StartRun(bool bFull);
	void RestartRun();
	ELeakRunState State() const { return RunState; }
	double Time() const { return Elapsed; }
	int32 KillCount() const { return Kills; }
#if !UE_BUILD_SHIPPING
	void QueueDeveloperSpawns(int32 Count);
	bool SwitchDeveloperMap();
	bool IsDeveloperPanelOpen() const { return bDeveloperPanelOpen; }
	int32 LivingEnemyCount() const { return LivingSlugs; }
	int32 PendingEnemyCount() const { return PendingDeveloperSpawns; }
#endif
	const TArray<ELeakUpgrade>& Choices() const { return Offers; }
	double Duration() const { return Rules().Duration; }
	const ULeakRunRules& Rules() const { return LeakRunRules(bFullRun); }
	const FLeakWave& Wave() const
	{
		static const FLeakWave Empty;
		return Rules().Waves.IsValidIndex(WaveIndex) ? Rules().Waves[WaveIndex] : Empty;
	}
	double FirstEvolution = -1.;
	int32 RewardRevision = 0;
	const TArray<FVector>& ChestLocations() const { return Chests; }
	const TArray<FLeakExperienceDrop>& Records() const { return ExperienceDrops; }
	bool SupplyExhausted() const { return bSupplyExhausted; }
	TArray<int32, TInlineAllocator<4>> EntryEdges() const;

private:
	friend class FLeakSnowfieldRoundTripTest;
	friend class FLeakFullRunTest;
	friend class FLeakOffscreenSpawnTest;
	void Simulate(ALeakArenaPawn& Pawn, const FVector& Movement, double Step);
	void SpawnGroup(FMassEntityManager& Manager);
	bool SpawnEnemyAtEdge(FMassEntityManager& Manager, int32 Edge, double Along, ELeakEnemy Kind = ELeakEnemy::Slug);
	bool UpdateSpawnView(const APlayerController& Controller, ALeakArenaPawn& Pawn);
	void UpdateInputMode();
#if !UE_BUILD_SHIPPING
	void SpawnDeveloperBatch();
	bool bDeveloperPanelOpen = false;
	int32 PendingDeveloperSpawns = 0;
#endif
	void AdvanceShots(FMassExecutionContext& Context, ULeakCombatComponent& Combat, double Step);
	void AdvanceBolts(FMassEntityManager& Manager, FMassExecutionContext& Context, double Step);
	void DetonateEmbers(FMassExecutionContext& Context, ULeakCombatComponent& Combat);
	void DamageSlug(FLeakSlugFragment& Slug, float Damage, const FVector& Source, ELeakDamage Type = ELeakDamage::Arts);
	void ResolveDeaths(FMassEntityManager& Manager, FMassExecutionContext& Context);
	int32 CreateSlugVisual(double Phase, const FVector& GroundPosition, ELeakEnemy Kind);
	void UpdateSlugVisuals();
	void UpdateRecordMesh(const APlayerController& Controller, const FVector& Target);
	void UpdateAttackVisuals(const ALeakArenaPawn& Pawn);
	void CheckSupply(const ULeakCombatComponent& Combat);
	void ChangeState(ELeakRunState NewState);
	void DrawField() const;

	UPROPERTY()
	TObjectPtr<ULeakSnowfieldComponent> Snowfield;
	UPROPERTY()
	TArray<TObjectPtr<USpineSkeletonDataAsset>> EnemySkeletons;
	UPROPERTY()
	TArray<TObjectPtr<USpineAtlasAsset>> EnemyAtlases;
	TArray<FVector2f> EnemyClipDurations;
	UPROPERTY()
	TObjectPtr<ULeakArenaWidget> Widget;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> AttackMesh;
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> RecordMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> ShadowPlane;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> ShadowMaterial;

	FMassEntityQuery SlugQuery;
	FMassArchetypeHandle SlugArchetype;
	ELeakRunState RunState = ELeakRunState::Combat;
	TArray<ELeakUpgrade> Offers;
	FRandomStream SupplyRandom;
	FRandomStream SpawnRandom;
	int32 Seed = ULeakArenaConfig::Get().DefaultSeed;
	bool bFullRun = false;
	int32 WaveIndex = 0;
	int32 WaveBatch = 0;
	double NextElite = 0.;
	int32 NextMinute = 60;
	int32 ReadyLevelsWithoutChest = 0;
	TArray<FVector> Chests;
	bool bHasSpawnView = false;
	FPlane SpawnPlanes[4];
	FVector SpawnCorners[4];
	TArray<double> EnemyVisualRadii;
	bool bSupplyExhausted = false;
	TArray<FLeakExperienceDrop> ExperienceDrops;
	TArray<FLeakFireShot> Shots;
	TArray<FLeakBolt> Bolts;
	TArray<FLeakFlash> Blasts;
	TSparseArray<FLeakSlugVisual> SlugVisuals;
	int32 LivingSlugs = 0;
	FQuat SlugSpriteRotation = FQuat::Identity;
	FVector SlashOrigin = FVector::ZeroVector;
	static constexpr double SlashTrailDuration = 0.20;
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
