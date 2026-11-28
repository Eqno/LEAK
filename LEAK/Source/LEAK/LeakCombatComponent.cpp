#include "LeakCombatComponent.h"

void ULeakCombatComponent::InitializeStartingEffects()
{
	const auto& Config = ULeakItemConfig::Get();
	if (Loadout.HasEffect(ELeakItemEffect::Altar))
		WarningEnd = Loadout.Altar().Cooldown * DeviceCooldownScale() + Config.WarningSeconds;
	if (Loadout.HasEffect(ELeakItemEffect::Barrier)) Barrier = Config.MaxBarrier;
	if (Loadout.HasEffect(ELeakItemEffect::RecordSkillCharge))
		AddSkillCharge(0., Skill().ChargeSeconds * (Config.InstantSkillChargePercent / 100.));
}

bool ULeakCombatComponent::ApplyUpgrade(FName Upgrade, double Now, bool bFromChest)
{
	const auto& Config = ULeakItemConfig::Get();
	const auto Effect = Config.Item(Upgrade).Effect;
	if (bFromChest && Effect == ELeakItemEffect::Recovery)
	{
		Health = FMath::Min(MaxHealth, Health + Config.RecoveryHealth);
		return true;
	}
	const double OldRate = SkillChargeRate();
	const int32 OldEffectRank = Loadout.EffectRank(Effect);
	if ((!bFromChest && Experience < ExperienceNeeded()) || !Loadout.Take(Upgrade)) return false;
	if (!bFromChest)
	{
		Experience -= ExperienceNeeded();
		++Level;
	}
	if (Effect == ELeakItemEffect::Altar && OldEffectRank == 0)
		WarningEnd = Now + Loadout.Altar().Cooldown * DeviceCooldownScale() + Config.WarningSeconds;
	if (Effect == ELeakItemEffect::Barrier) Barrier = Config.MaxBarrier;
	const double NewRate = SkillChargeRate();
	if (NewRate > OldRate)
	{
		const double ChargeStart = IsCasting() ? CastStart + Skill().Duration : Now;
		if (SkillReadyAt > ChargeStart)
			SkillReadyAt = ChargeStart + (SkillReadyAt - ChargeStart) * (OldRate / NewRate);
	}
	if (Effect == ELeakItemEffect::RecordSkillCharge && OldEffectRank == 0)
		AddSkillCharge(Now, Skill().ChargeSeconds * (Config.InstantSkillChargePercent / 100.));
	return true;
}

double ULeakCombatComponent::SkillChargeRate() const
{
	const auto& Config = ULeakItemConfig::Get();
	return FMath::Max(0.1, 1. + Config.SkillChargeBonus * Loadout.EffectRank(ELeakItemEffect::SkillCharge));
}

double ULeakCombatComponent::DeviceCooldownScale() const
{
	const auto& Config = ULeakItemConfig::Get();
	const double TalentScale = Uses(TEXT("Exusiai")) ? 0.88 : Uses(TEXT("SilverAsh")) ? 0.90 : 1.;
	return TalentScale * FMath::Max(0.1, 1. - Config.DeviceCooldownReduction * Loadout.EffectRank(ELeakItemEffect::SkillCharge));
}

void ULeakCombatComponent::AddSkillCharge(double Now, double ChargePoints)
{
	if (ChargePoints <= 0.) return;
	const double ChargeStart = IsCasting() ? CastStart + Skill().Duration : Now;
	if (SkillReadyAt <= ChargeStart) return;
	SkillReadyAt = FMath::Max(ChargeStart, SkillReadyAt - ChargePoints / SkillChargeRate());
}

void ULeakCombatComponent::OnRecordCollected(double Now)
{
	const int32 Rank = Loadout.EffectRank(ELeakItemEffect::RecordSkillCharge);
	if (Rank > 0) AddSkillCharge(Now, ULeakItemConfig::Get().RecordSkillCharge * Rank);
}

float ULeakCombatComponent::Damage(float Base, ELeakDamage Type) const
{
	const bool bBoosted = Loadout.HasEffect(Type == ELeakDamage::Physical ? ELeakItemEffect::PhysicalBonus : ELeakItemEffect::ArtsBonus);
	return bBoosted ? Base * (1.f + Loadout.RelicBonusPercent / 100.f) : Base;
}

void ULeakCombatComponent::TakeContactHit(double Now, float BaseDamage)
{
	TakeHit(Now, BaseDamage, true);
}

void ULeakCombatComponent::TakeHit(double Now, float BaseDamage, bool bContact)
{
	const auto& Config = ULeakItemConfig::Get();
	const bool bArmored = Loadout.HasEffect(ELeakItemEffect::ContactArmor);
	if (Health <= 0.f || Now < LastContactHit + (bArmored ? Config.ArmoredInvulnerability : Config.ContactInvulnerability)) return;
	if (bContact && Uses(TEXT("W")) && Now >= NextAmbush)
	{
		NextAmbush = Now + 6.;
		LastContactHit = Now;
		return;
	}
	NextAmbush = Now + 6.;
	if (bContact && Uses(TEXT("SilverAsh")) && IsCasting()) BaseDamage *= 1.3f;
	const float Incoming = bContact && bArmored ? FMath::Max(Config.MinimumContactDamage, BaseDamage - Config.ContactReduction) : BaseDamage;
	const float Absorbed = FMath::Min(Barrier, Incoming);
	Barrier -= Absorbed;
	Health = FMath::Max(0.f, Health - (Incoming - Absorbed));
	LastContactHit = Now;
	NextBarrierRegen = Now + Config.BarrierInterval;
}

void ULeakCombatComponent::AdvanceBarrier(double Now)
{
	const auto& Config = ULeakItemConfig::Get();
	if (!Loadout.HasEffect(ELeakItemEffect::Barrier) || Barrier >= Config.MaxBarrier || Now < NextBarrierRegen) return;
	Barrier = FMath::Min(Config.MaxBarrier, Barrier + Config.BarrierRegen);
	NextBarrierRegen += Config.BarrierInterval;
}

bool ULeakCombatComponent::StartCast(double Now, const FVector& Facing)
{
	if (!IsSkillReady(Now)) return false;
	CastStart = Now;
	WaveIndex = 0;
	CastDirection = Facing;
	NextSkillPulse = Now;
	NextSelfDamage = Now + 1.;
	SkillReadyAt = Now + Skill().Duration + Skill().ChargeSeconds / SkillChargeRate();
	return true;
}

bool ULeakCombatComponent::TakeFireWave(double Now, int32& Rays)
{
	if (!IsCasting()) return false;
	const auto& Config = ULeakItemConfig::Get();
	const double Age = Now - CastStart;
	if (UsesFireWaves() && Config.FireWaves.IsValidIndex(WaveIndex) && Age >= Config.FireWaves[WaveIndex].Time)
	{
		Rays = Config.FireWaves[WaveIndex].Rays;
		++WaveIndex;
		return true;
	}
	if (Uses(TEXT("Ifrit")) && NextSelfDamage <= CastStart + Skill().Duration && Now >= NextSelfDamage)
	{
		Health = FMath::Min(Health, FMath::Max(1.f, Health - 2.f));
		NextSelfDamage += 1.;
	}
	if (Age >= Skill().Duration) WaveIndex = -1;
	return false;
}

bool ULeakCombatComponent::IsWarning(double Now) const
{
	return Loadout.HasEffect(ELeakItemEffect::Altar) && Now >= WarningEnd - ULeakItemConfig::Get().WarningSeconds && Now < WarningEnd;
}

void ULeakCombatComponent::AdvanceHeater(double Now, double Step, const FVector& From, const FVector& To)
{
	if (!Loadout.HasEffect(ELeakItemEffect::Altar)) return;
	const auto& Config = ULeakItemConfig::Get();
	Embers.RemoveAllSwap([Now](const FLeakEmber& Ember) { return Ember.Expires <= Now; });
	if (Loadout.EffectRank(ELeakItemEffect::Altar) >= Config.EmberUnlockRank && !From.Equals(To))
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
	WaveRadius = ActiveHeatRadius * FMath::Clamp((Now - WarningEnd) / FMath::Max(UE_DOUBLE_SMALL_NUMBER, Config.WaveSeconds), 0., 1.);
	if (Now >= WarningEnd + Config.WaveSeconds)
	{
		WarningEnd += Config.WaveSeconds + Loadout.Altar().Cooldown * DeviceCooldownScale() + Config.WarningSeconds;
	}
}
