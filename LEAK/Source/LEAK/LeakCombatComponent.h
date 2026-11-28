#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LeakCombatComponent.generated.h"

enum class ELeakUpgrade : uint8 { Heater, Blade, RiotGear };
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
	float Health = 100.f;
	int32 Experience = 0;
	int32 Level = 1;
	int32 HeaterLevel = 1;
	bool bHasBlade = false;
	bool bHasRiotGear = false;

	int32 ExperienceNeeded() const { return 4 + (Level - 1) * 2; }
	TArray<ELeakUpgrade> AvailableUpgrades() const;
	void ApplyUpgrade(ELeakUpgrade Upgrade);
	float Damage(float Base, ELeakDamage Type) const;
	void TakeContactHit(double Now);
	double LastContactHitTime() const { return LastContactHit; }

	double NextSlash = 0.;
	double SkillReadyAt = 60.;
	bool IsCasting() const { return WaveIndex >= 0; }
	bool StartCast(double Now, const FVector& Facing);
	bool TakeFireWave(double Now, int32& Rays);
	FVector CastDirection = FVector::ForwardVector;

	// Negative radii indicate that the wave is outside its expansion phase.
	double PreviousRadius = -1.;
	double WaveRadius = -1.;
	double WarningEnd = 8.5;
	int32 HeatWaveId = 0;
	FVector HeatCenter = FVector::ZeroVector;
	bool IsWarning(double Now) const;
	void AdvanceHeater(double Now, double Step, const FVector& From, const FVector& To);
	TArray<FLeakEmber> Embers;

private:
	double LastContactHit = -1.;
	double CastStart = 0.;
	int32 WaveIndex = -1;
	double MovingTime = 0.;
	double ActiveHeatRadius = 0.;
};
