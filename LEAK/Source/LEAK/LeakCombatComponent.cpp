#include "LeakCombatComponent.h"

bool ULeakCombatComponent::ApplyUpgrade(ELeakUpgrade Upgrade, double Now, bool bFromChest)
{
	if (bFromChest && Upgrade == ELeakUpgrade::Recovery)
	{
		Health = FMath::Min(MaxHealth, Health + 25.f);
		return true;
	}
	if ((!bFromChest && Experience < ExperienceNeeded()) || !Loadout.Take(Upgrade)) return false;
	if (!bFromChest)
	{
		Experience -= ExperienceNeeded();
		++Level;
	}
	if (Upgrade == ELeakUpgrade::Heater && Loadout.Rank(Upgrade) == 1)
		WarningEnd = Now + Loadout.Altar().Cooldown + 0.5;
	if (Upgrade == ELeakUpgrade::LivingArmor) Barrier = FLeakLoadout::MaxBarrier;
	return true;
}

float ULeakCombatComponent::Damage(float Base, ELeakDamage Type) const
{
	const bool bBoosted = Loadout.Has(Type == ELeakDamage::Physical ? ELeakUpgrade::Blade : ELeakUpgrade::RiotGear);
	return bBoosted ? Base * (1.f + Loadout.RelicBonusPercent / 100.f) : Base;
}

void ULeakCombatComponent::TakeContactHit(double Now, float BaseDamage)
{
	const bool bArmored = Loadout.Has(ELeakUpgrade::SteamArmor);
	if (Health <= 0.f || Now < LastContactHit + (bArmored ? 0.85 : 0.65)) return;
	const float Incoming = bArmored ? FMath::Max(1.f, BaseDamage - 3.f) : BaseDamage;
	const float Absorbed = FMath::Min(Barrier, Incoming);
	Barrier -= Absorbed;
	Health = FMath::Max(0.f, Health - (Incoming - Absorbed));
	LastContactHit = Now;
	NextBarrierRegen = Now + 30.;
}

void ULeakCombatComponent::AdvanceBarrier(double Now)
{
	if (!Loadout.Has(ELeakUpgrade::LivingArmor) || Barrier >= FLeakLoadout::MaxBarrier || Now < NextBarrierRegen) return;
	Barrier = FMath::Min(FLeakLoadout::MaxBarrier, Barrier + 15.f);
	NextBarrierRegen += 30.;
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
	return Loadout.Has(ELeakUpgrade::Heater) && Now >= WarningEnd - 0.5 && Now < WarningEnd;
}

void ULeakCombatComponent::AdvanceHeater(double Now, double Step, const FVector& From, const FVector& To)
{
	if (!Loadout.Has(ELeakUpgrade::Heater)) return;
	Embers.RemoveAllSwap([Now](const FLeakEmber& Ember) { return Ember.Expires <= Now; });
	if (Loadout.Rank(ELeakUpgrade::Heater) >= 2 && !From.Equals(To))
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
		ActiveHeatRadius = Loadout.Altar().Radius;
		++HeatWaveId;
	}
	WaveRadius = ActiveHeatRadius * FMath::Clamp((Now - WarningEnd) / 0.45, 0., 1.);
	if (Now >= WarningEnd + 0.45)
	{
		WarningEnd += 0.45 + Loadout.Altar().Cooldown + 0.5;
	}
}
