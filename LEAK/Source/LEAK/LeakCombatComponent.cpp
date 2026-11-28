#include "LeakCombatComponent.h"

TArray<ELeakUpgrade> ULeakCombatComponent::AvailableUpgrades() const
{
	TArray<ELeakUpgrade> Options;
	if (HeaterLevel < 4) Options.Add(ELeakUpgrade::Heater);
	if (!bHasBlade) Options.Add(ELeakUpgrade::Blade);
	if (!bHasRiotGear) Options.Add(ELeakUpgrade::RiotGear);
	return Options;
}

void ULeakCombatComponent::ApplyUpgrade(ELeakUpgrade Upgrade)
{
	Experience -= ExperienceNeeded();
	++Level;
	switch (Upgrade)
	{
	case ELeakUpgrade::Heater: ++HeaterLevel; break;
	case ELeakUpgrade::Blade: bHasBlade = true; break;
	case ELeakUpgrade::RiotGear: bHasRiotGear = true; break;
	}
}

float ULeakCombatComponent::Damage(float Base, ELeakDamage Type) const
{
	const bool bBoosted = Type == ELeakDamage::Physical ? bHasBlade : bHasRiotGear;
	return Base * (bBoosted ? 1.5f : 1.f);
}

void ULeakCombatComponent::TakeContactHit(double Now)
{
	if (Health > 0.f && Now >= LastContactHit + 0.65)
	{
		Health = FMath::Max(0.f, Health - 10.f);
		LastContactHit = Now;
	}
}

bool ULeakCombatComponent::StartCast(double Now, const FVector& Facing)
{
	if (IsCasting() || Now < SkillReadyAt) return false;
	CastStart = Now;
	WaveIndex = 0;
	CastDirection = Facing;
	SkillReadyAt = Now + 6. + 60.;
	return true;
}

bool ULeakCombatComponent::TakeFireWave(double Now, int32& Rays)
{
	if (!IsCasting()) return false;
	static constexpr double Offsets[] = {0.25, 1.25, 2.25, 3., 3.75, 4.5, 5.25};
	const double Age = Now - CastStart;
	if (WaveIndex < UE_ARRAY_COUNT(Offsets) && Age >= Offsets[WaveIndex])
	{
		Rays = WaveIndex < 3 ? 3 : 5;
		++WaveIndex;
		return true;
	}
	if (Age >= 6.) WaveIndex = -1;
	return false;
}

bool ULeakCombatComponent::IsWarning(double Now) const
{
	return Now >= WarningEnd - 0.5 && Now < WarningEnd;
}

void ULeakCombatComponent::AdvanceHeater(double Now, double Step, const FVector& From, const FVector& To)
{
	Embers.RemoveAllSwap([Now](const FLeakEmber& Ember) { return Ember.Expires <= Now; });
	if (HeaterLevel >= 2 && !From.Equals(To))
	{
		MovingTime += Step;
		if (MovingTime >= 0.35)
		{
			MovingTime -= 0.35;
			Embers.Add({FMath::Lerp(From, To, 1. - MovingTime / Step), Now - MovingTime + 2.5});
		}
	}

	PreviousRadius = WaveRadius;
	WaveRadius = -1.;
	if (Now < WarningEnd) return;
	if (PreviousRadius < 0.)
	{
		// Interpolate the player's position at the precise end of the warning.
		HeatCenter = FMath::Lerp(From, To, FMath::Clamp(1. - (Now - WarningEnd) / Step, 0., 1.));
		static constexpr double Radii[] = {260., 320., 320., 380.};
		ActiveHeatRadius = Radii[HeaterLevel - 1];
		++HeatWaveId;
	}
	WaveRadius = ActiveHeatRadius * FMath::Clamp((Now - WarningEnd) / 0.45, 0., 1.);
	if (Now >= WarningEnd + 0.45)
	{
		WarningEnd += 0.45 + (HeaterLevel >= 3 ? 7. : 8.) + 0.5;
	}
}
