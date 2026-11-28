#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "LeakCombatComponent.h"
#include "LeakRunRules.h"
#include "LeakArenaConfig.h"
#include "LeakAudioConfig.h"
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
class USpineSkeletonComponent;
class USpineSkeletonRendererComponent;
class USoundBase;
class UAudioComponent;

enum class ELeakRunState : uint8 { SelectMode, Combat, Supply, Chest, Victory, Defeat };

USTRUCT()
struct FLeakSoundPlayback
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<USoundBase> Sound;
	UPROPERTY() TObjectPtr<USoundAttenuation> Attenuation;
	bool bSpatial = false;
	float Pitch = 1.f;
	FName RequiredItem;
	int32 MinLevel = 0;
	float Volume = 1.f;
	double MinInterval = 0.;
	double NextPlayTime = 0.;
};

USTRUCT()
struct FLeakSlugFragment : public FMassFragment
{
	GENERATED_BODY()

	FVector Position = FVector::ZeroVector;
	float Health = 0.f;
	FName Kind = TEXT("Slug");
	double SlowUntil = 0.;
	double StunUntil = 0.;
	double SpiritualDestructionUntil = 0.;
	void ApplySpiritualDestruction(double Now) { SpiritualDestructionUntil = Now + 4.; }
	double ArtsVulnerableUntil = 0.;
	double FlameVulnerableUntil = 0.;
	float ArtsVulnerability = 0.f;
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
	bool SetOperatorRig(const FString& Skeleton, const FString& Atlas);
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
	UFUNCTION()
	void ApplyTalulahFootsteps(USpineSkeletonComponent* Component);

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;
	FVector LastStepDisplacement = FVector::ZeroVector;
	UPROPERTY()
	TObjectPtr<USpineSkeletonAnimationComponent> Animation;
	UPROPERTY()
	TObjectPtr<USpineSkeletonRendererComponent> Sprite;
	bool bSpineReady = false;
	double StridePhase = 0.;
	float TalulahWalkWeight = 0.f;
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
	double Radius;
	bool bBoltHit = false;
};

struct FLeakExperienceDrop
{
	FVector Position;
	int32 Value;
	double PickupTime = -1.;
};

enum class ELeakProjectile : uint8 { Crossbow, GuardianRound, Tenzin, WolfBlade };

struct FLeakBolt
{
	FVector Position;
	FVector Direction;
	double RemainingRange;
	int32 RemainingHits;
	float Damage;
	TSet<FMassEntityHandle> Hit;
	ELeakDamage Type = ELeakDamage::Physical;
	ELeakProjectile Projectile = ELeakProjectile::Crossbow;
	double Knockback = 0.;
	float FollowUpArtsDamage = 0.f;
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
	FName Kind = TEXT("Slug");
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
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	const ULeakSnowfieldComponent* GetSnowfield() const { return Snowfield; }

	void ChooseUpgrade(int32 Slot);
	bool StartRun(FName ModeId);
	FName SelectedOperator = TEXT("Talulah");
	bool SelectStage(int32 MapIndex);
	void RestartRun(bool bReturnToMenu = false);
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
	const TArray<FName>& Choices() const { return Offers; }
	double Duration() const { return Rules().Duration; }
	const FLeakRunRules& Rules() const
	{
		static const FLeakRunRules Empty;
		return ActiveRules ? *ActiveRules : Empty;
	}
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
	bool SpawnEnemyAtEdge(FMassEntityManager& Manager, int32 Edge, double Along, FName Kind = ULeakArenaConfig::Get().DefaultEnemy);
	bool UpdateSpawnView(const APlayerController& Controller, ALeakArenaPawn& Pawn);
	void UpdateInputMode();
#if !UE_BUILD_SHIPPING
	void SpawnDeveloperBatch();
	bool bDeveloperPanelOpen = false;
	int32 PendingDeveloperSpawns = 0;
#endif
	void AdvanceOperatorWeapon(ALeakArenaPawn& Pawn, FMassEntityManager& Manager, FMassExecutionContext& Context, bool bCastStarted, double Step);
	struct FTimedCharge
	{
		FMassEntityHandle Target;
		FVector Position;
		double Expires;
	};
	TArray<FTimedCharge> Charges;
	struct FGrenade
	{
		FVector Origin;
		FVector Impact;
		double LaunchTime;
		double ImpactTime;
		double Radius;
		float Damage;
		bool bStuns;
	};
	TArray<FGrenade> Grenades;
	struct FDeathBlast
	{
		FVector Center;
		double Expires;
		double Radius;
		float Damage;
	};
	TArray<FDeathBlast> DeathBlasts;
	double NextTalentCharge = 6.;
	int32 BurstRemaining = 0;
	int32 GrenadeCount = 0;
	FVector ScorchCenter = FVector::ZeroVector;
	double ScorchUntil = 0.;
	double NextScorch = 0.;
	FVector FlameStart = FVector::ZeroVector;
	FVector FlameEnd = FVector::ZeroVector;
	double FlameWidth = 0.;
	double FlameUntil = 0.;
	double NextBurstShot = 0.;
	void AdvanceShots(FMassExecutionContext& Context, ULeakCombatComponent& Combat, double Step);
	void EquipWeaponPattern(ALeakArenaPawn& Pawn, FName Item);
	void AdvanceWeaponPatterns(FMassExecutionContext& Context, ALeakArenaPawn& Pawn);
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<ULeakWeaponPattern>> WeaponPatterns;
	TMap<FName, double> NextWeaponAttack;
	void AdvanceBolts(FMassEntityManager& Manager, FMassExecutionContext& Context, double Step);
	void DetonateEmbers(FMassExecutionContext& Context, ULeakCombatComponent& Combat);
	void DamageSlug(FLeakSlugFragment& Slug, float Damage, const FVector& Source, ELeakDamage Type = ELeakDamage::Arts);
	void ResolveDeaths(FMassEntityManager& Manager, FMassExecutionContext& Context);
	int32 CreateSlugVisual(double Phase, const FVector& GroundPosition, FName Kind);
	void UpdateSlugVisuals();
	void UpdateRecordMesh(const APlayerController& Controller, const FVector& Target);
	void UpdateAttackVisuals(const ALeakArenaPawn& Pawn);
	void CheckSupply(const ULeakCombatComponent& Combat);
	void ChangeState(ELeakRunState NewState);
	void UpdateMusic();
	void StartMusicLoop(UAudioComponent* FinishedIntro);
	FName PlayingMusic;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> MusicPlayer;
	UPROPERTY(Transient) TObjectPtr<USoundBase> MusicLoop;
	void DrawField() const;
	void PlayArenaSound(FName Event, TOptional<FVector> Origin = {});
	void PlaySoundCue(FLeakSoundPlayback& Cue, const ALeakArenaPawn* Pawn, TOptional<FVector> Origin);
	TMultiMap<FName, FName> SoundTriggers;

	UPROPERTY(Transient)
	TMap<FName, FLeakSoundPlayback> ArenaSounds;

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
	TArray<FName> Offers;
	FRandomStream SupplyRandom;
	FRandomStream SpawnRandom;
	int32 Seed = ULeakArenaConfig::Get().DefaultSeed;
	const FLeakRunRules* ActiveRules = nullptr;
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
