#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LeakLoadout.h"
#include "LeakOperator.h"
#include "LeakArenaConfig.h"
#include "LeakCombatComponent.generated.h"

enum class ELeakDamage : uint8 { Physical, Arts };

struct FLeakEmber
{
	FVector Position;
	double Expires;
};

UCLASS()
class ULeakCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	float MaxHealth = FMath::Max(1.f, ULeakArenaConfig::Get().PlayerHealth);
	float Health = MaxHealth;
	int32 Experience = 0;
	int32 Level = 1;
	FLeakLoadout Loadout;
	const FLeakOperator* Operator = nullptr;
	bool Uses(FName Id) const { return Operator && Operator->Id == Id; }
	bool UsesFireWaves() const { return !Operator || Operator->IsTalulah(); }
	const FLeakSkillConfig& Skill() const { return Operator ? Operator->Skill() : ULeakItemConfig::Get().Skill; }
	double NextSkillPulse = 0.;
	double NextSelfDamage = 0.;
	double NextAmbush = 6.;
	float Barrier = 0.f;

	int32 ExperienceNeeded() const { return FMath::Max(1, ULeakArenaConfig::Get().FirstLevelXP + (Level - 1) * ULeakArenaConfig::Get().XPPerLevel); }
	void InitializeStartingEffects();
	bool ApplyUpgrade(FName Upgrade, double Now = 0., bool bFromChest = false);
	void AdvanceBarrier(double Now);
	float Damage(float Base, ELeakDamage Type) const;
	void TakeContactHit(double Now, float BaseDamage = ULeakArenaConfig::Get().Enemy(ULeakArenaConfig::Get().DefaultEnemy).ContactDamage);
	void TakeHit(double Now, float BaseDamage, bool bContact);
	double LastContactHitTime() const { return LastContactHit; }

	double NextSlash = 0.;
	double NextBolt = 0.;
	double SkillReadyAt = ULeakItemConfig::Get().Skill.InitialCooldown;
	double SkillChargeRate() const;
	double DeviceCooldownScale() const;
	void AddSkillCharge(double Now, double ChargePoints);
	void OnRecordCollected(double Now);
	bool IsCasting() const { return WaveIndex >= 0; }
	bool IsSkillReady(double Now) const { return !IsCasting() && Now >= SkillReadyAt; }
	bool StartCast(double Now, const FVector& Facing);
	bool TakeFireWave(double Now, int32& Rays);
	FVector CastDirection = FVector::ForwardVector;

	// Negative radii indicate that the wave is outside its expansion phase.
	double PreviousRadius = -1.;
	double WaveRadius = -1.;
	double WarningEnd = Loadout.HasEffect(ELeakItemEffect::Altar) ? Loadout.Altar().Cooldown + ULeakItemConfig::Get().WarningSeconds : 0.;
	int32 HeatWaveId = 0;
	FVector HeatCenter = FVector::ZeroVector;
	bool IsWarning(double Now) const;
	void AdvanceHeater(double Now, double Step, const FVector& From, const FVector& To);
	TArray<FLeakEmber> Embers;

private:
	double LastContactHit = -TNumericLimits<double>::Max();
	double NextBarrierRegen = 0.;
	double CastStart = 0.;
	int32 WaveIndex = -1;
	double MovingTime = 0.;
	double ActiveHeatRadius = 0.;
};
