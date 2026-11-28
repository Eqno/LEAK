#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LeakLoadout.h"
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
	static constexpr float MaxHealth = 100.f;
	float Health = MaxHealth;
	int32 Experience = 0;
	int32 Level = 1;
	FLeakLoadout Loadout;
	float Barrier = 0.f;

	int32 ExperienceNeeded() const { return 4 + (Level - 1) * 2; }
	bool ApplyUpgrade(ELeakUpgrade Upgrade, double Now = 0., bool bFromChest = false);
	void AdvanceBarrier(double Now);
	float Damage(float Base, ELeakDamage Type) const;
	void TakeContactHit(double Now, float BaseDamage = 10.f);
	double LastContactHitTime() const { return LastContactHit; }

	double NextSlash = 0.;
	double NextBolt = 0.;
	double SkillReadyAt = ULeakItemConfig::Get().Skill.ChargeSeconds;
	bool IsCasting() const { return WaveIndex >= 0; }
	bool StartCast(double Now, const FVector& Facing);
	bool TakeFireWave(double Now, int32& Rays);
	FVector CastDirection = FVector::ForwardVector;

	// Negative radii indicate that the wave is outside its expansion phase.
	double PreviousRadius = -1.;
	double WaveRadius = -1.;
	double WarningEnd = Loadout.Altar().Cooldown + ULeakItemConfig::Get().WarningSeconds;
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
