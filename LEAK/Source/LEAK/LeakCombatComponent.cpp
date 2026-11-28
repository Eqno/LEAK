#include "LeakCombatComponent.h"

bool ULeakCombatComponent::ApplyUpgrade(ELeakUpgrade Upgrade, double Now, bool bFromChest)
{
	if (bFromChest && Upgrade == ELeakUpgrade::Recovery)
	{
		Health = FMath::Min(MaxHealth, Health + ULeakItemConfig::Get().RecoveryHealth);
		return true;
	}
	if ((!bFromChest && Experience < ExperienceNeeded()) || !Loadout.Take(Upgrade)) return false;
	if (!bFromChest)
	{
		Experience -= ExperienceNeeded();
		++Level;
	}
	if (Upgrade == ELeakUpgrade::Heater && Loadout.Rank(Upgrade) == 1)
		WarningEnd = Now + Loadout.Altar().Cooldown + ULeakItemConfig::Get().WarningSeconds;
	if (Upgrade == ELeakUpgrade::LivingArmor) Barrier = ULeakItemConfig::Get().MaxBarrier;
	return true;
}

float ULeakCombatComponent::Damage(float Base, ELeakDamage Type) const
{
	const bool bBoosted = Loadout.Has(Type == ELeakDamage::Physical ? ELeakUpgrade::Blade : ELeakUpgrade::RiotGear);
	return bBoosted ? Base * (1.f + Loadout.RelicBonusPercent / 100.f) : Base;
}

void ULeakCombatComponent::TakeContactHit(double Now, float BaseDamage)
{
	const auto& Config = ULeakItemConfig::Get();
	const bool bArmored = Loadout.Has(ELeakUpgrade::SteamArmor);
	if (Health <= 0.f || Now < LastContactHit + (bArmored ? Config.ArmoredInvulnerability : Config.ContactInvulnerability)) return;
	const float Incoming = bArmored ? FMath::Max(Config.MinimumContactDamage, BaseDamage - Config.ContactReduction) : BaseDamage;
	const float Absorbed = FMath::Min(Barrier, Incoming);
	Barrier -= Absorbed;
	Health = FMath::Max(0.f, Health - (Incoming - Absorbed));
	LastContactHit = Now;
	NextBarrierRegen = Now + Config.BarrierInterval;
}

void ULeakCombatComponent::AdvanceBarrier(double Now)
{
	const auto& Config = ULeakItemConfig::Get();
	if (!Loadout.Has(ELeakUpgrade::LivingArmor) || Barrier >= Config.MaxBarrier || Now < NextBarrierRegen) return;
	Barrier = FMath::Min(Config.MaxBarrier, Barrier + Config.BarrierRegen);
	NextBarrierRegen += Config.BarrierInterval;
}

bool ULeakCombatComponent::StartCast(double Now, const FVector& Facing)
{
	if (IsCasting() || Now < SkillReadyAt) return false;
	CastStart = Now;
	WaveIndex = 0;
	CastDirection = Facing;
	const auto& Skill = ULeakItemConfig::Get().Skill;
	SkillReadyAt = Now + Skill.Duration + Skill.ChargeSeconds;
	return true;
}

bool ULeakCombatComponent::TakeFireWave(double Now, int32& Rays)
{
	if (!IsCasting()) return false;
	const auto& Config = ULeakItemConfig::Get();
	const double Age = Now - CastStart;
	if (Config.FireWaves.IsValidIndex(WaveIndex) && Age >= Config.FireWaves[WaveIndex].Time)
	{
		Rays = Config.FireWaves[WaveIndex].Rays;
		++WaveIndex;
		return true;
	}
	if (Age >= Config.Skill.Duration) WaveIndex = -1;
	return false;
}

bool ULeakCombatComponent::IsWarning(double Now) const
{
	return Loadout.Has(ELeakUpgrade::Heater) && Now >= WarningEnd - ULeakItemConfig::Get().WarningSeconds && Now < WarningEnd;
}

void ULeakCombatComponent::AdvanceHeater(double Now, double Step, const FVector& From, const FVector& To)
{
	if (!Loadout.Has(ELeakUpgrade::Heater)) return;
	const auto& Config = ULeakItemConfig::Get();
	Embers.RemoveAllSwap([Now](const FLeakEmber& Ember) { return Ember.Expires <= Now; });
	if (Loadout.Rank(ELeakUpgrade::Heater) >= Config.EmberUnlockRank && !From.Equals(To))
	{
		MovingTime += Step;
		if (MovingTime >= Config.EmberInterval)
		{
			MovingTime -= Config.EmberInterval;
			Embers.Add({FMath::Lerp(From, To, 1. - MovingTime / Step), Now - MovingTime + Config.EmberLifetime});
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
	WaveRadius = ActiveHeatRadius * FMath::Clamp((Now - WarningEnd) / Config.WaveSeconds, 0., 1.);
	if (Now >= WarningEnd + Config.WaveSeconds)
	{
		WarningEnd += Config.WaveSeconds + Loadout.Altar().Cooldown + Config.WarningSeconds;
	}
}
