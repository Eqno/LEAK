#include "LeakArenaMode.h"
#include "LeakVisualConfig.h"
#include "MassEntityManager.h"
#include "MassExecutionContext.h"

void ALeakArenaMode::AdvanceOperatorWeapon(ALeakArenaPawn& Pawn, FMassEntityManager& Manager,
	FMassExecutionContext& Context, bool bCastStarted, double Step)
{
	auto& Combat = *Pawn.Combat;
	const auto& Op = *Combat.Operator;
	const int32 Rank = Combat.Loadout.Rank(Op.Weapon);
	if (!Op.Ranks.IsValidIndex(Rank - 1)) return;
	const auto& Stats = Op.Ranks[Rank - 1];
	const FVector Origin = Pawn.GetActorLocation();
	const bool bActive = Combat.IsCasting();
	const bool bIfrit = Combat.Uses(TEXT("Ifrit"));
	const bool bW = Combat.Uses(TEXT("W"));
	const bool bSilver = Combat.Uses(TEXT("SilverAsh"));
	const bool bWolf = Combat.Uses(TEXT("Lappland"));
	const bool bTrueSilver = bSilver && bActive;
	if (bTrueSilver)
	{
		const double Yaw = FMath::FixedTurn(Combat.CastDirection.Rotation().Yaw, Pawn.Facing.Rotation().Yaw, 90. * Step);
		Combat.CastDirection = FRotator(0., Yaw, 0.).Vector();
	}

	auto Blast = [&](FVector Center, double Radius, float Base, ELeakDamage Type, double Stun, float ArtsDebuff, double StunRadius = 0.)
	{
		Blasts.Add({Center, Elapsed + ULeakVisualConfig::Get().FlashSeconds, Radius});
		SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
		{
			for (auto& Enemy : Chunk.GetMutableFragmentView<FLeakSlugFragment>())
			{
				const double DistanceSq = FVector::DistSquared2D(Center, Enemy.Position);
				if (Enemy.Health <= 0.f || DistanceSq > Radius * Radius) continue;
				DamageSlug(Enemy, Combat.Damage(Base, Type), Center, Type);
				if (Stun > 0. && DistanceSq <= StunRadius * StunRadius)
					Enemy.StunUntil = FMath::Max(Enemy.StunUntil, Elapsed + Stun);
				if (ArtsDebuff > 0.f)
				{
					Enemy.ArtsVulnerability = ArtsDebuff;
					Enemy.ArtsVulnerableUntil = Elapsed + 4.;
				}
			}
		});
	};
	for (int32 I = Charges.Num() - 1; I >= 0; --I)
	{
		auto& Charge = Charges[I];
		if (Manager.IsEntityValid(Charge.Target))
			Charge.Position = Manager.GetFragmentDataChecked<FLeakSlugFragment>(Charge.Target).Position;
		if (Elapsed < Charge.Expires) continue;
		Blast(Charge.Position, 200., 48.f, ELeakDamage::Physical, 2., 0.f, 200.);
		Charges.RemoveAtSwap(I);
	}
	for (int32 I = Grenades.Num() - 1; I >= 0; --I)
	{
		const FGrenade& Grenade = Grenades[I];
		if (Elapsed < Grenade.ImpactTime) continue;
		Blast(Grenade.Impact, Grenade.Radius, Grenade.Damage, ELeakDamage::Physical, Grenade.bStuns ? 0.5 : 0., 0.f, 80.);
		PlayArenaSound(TEXT("FireImpact"), Grenade.Impact);
		Grenades.RemoveAtSwap(I);
	}
	if (bIfrit)
	{
		if (Elapsed >= NextTalentCharge)
		{
			Combat.AddSkillCharge(Elapsed, 2.);
			NextTalentCharge += 6.;
		}
		if (bActive && Elapsed >= Combat.NextSkillPulse)
		{
			Blast(Origin, 420., 14.f, ELeakDamage::Arts, 0., 0.35f);
			Combat.NextSkillPulse += 0.5;
		}
		if (Elapsed <= ScorchUntil && Elapsed >= NextScorch)
		{
			Blast(ScorchCenter, 80., 10.f, ELeakDamage::Arts, 0., 0.f);
			NextScorch += 1.;
		}
	}
	if (bCastStarted && (bSilver || Combat.Uses(TEXT("Exusiai"))))
	{
		BurstRemaining = 0;
		Combat.NextSlash = Elapsed;
	}
	const bool bBurst = BurstRemaining > 0 && Elapsed >= NextBurstShot;
	if (!bBurst && Elapsed < Combat.NextSlash && !(bCastStarted && bW)) return;

	const double Range = bSilver && bActive ? 650. : Stats.Range;
	struct FTarget { FMassEntityHandle Entity; double Distance; float Health; };
	TArray<FTarget, TInlineAllocator<32>> Targets, BombTargets;
	SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
	{
		auto Enemies = Chunk.GetFragmentView<FLeakSlugFragment>();
		for (int32 I = 0; I < Enemies.Num(); ++I)
		{
			const auto& Enemy = Enemies[I];
			if (Enemy.Health <= 0.f) continue;
			const FTarget Target{Chunk.GetEntity(I), FVector::DistSquared2D(Enemy.Position, Origin), Enemy.Health};
			if (Target.Distance <= Range * Range) Targets.Add(Target);
			if (bCastStarted && bW)
			{
				bool bVisible = bHasSpawnView;
				for (const FPlane& Plane : SpawnPlanes)
					if (bVisible && Plane.PlaneDot(Enemy.Position) > 0.) bVisible = false;
				if (bVisible) BombTargets.Add(Target);
			}
		}
	});
	if (!BombTargets.IsEmpty())
	{
		BombTargets.Sort([](const FTarget& A, const FTarget& B) { return A.Health > B.Health; });
		for (int32 I = 0; I < FMath::Min(4, BombTargets.Num()); ++I)
		{
			const auto Entity = BombTargets[I].Entity;
			Charges.Add({Entity, Manager.GetFragmentDataChecked<FLeakSlugFragment>(Entity).Position, Elapsed + 2.5});
		}
	}
	if (Targets.IsEmpty())
	{
		BurstRemaining = 0;
		Combat.NextSlash = FMath::Max(Combat.NextSlash, Elapsed + 0.06);
		return;
	}
	if (!bBurst && Elapsed < Combat.NextSlash) return;
	Targets.Sort([](const FTarget& A, const FTarget& B) { return A.Distance < B.Distance; });
	auto& First = Manager.GetFragmentDataChecked<FLeakSlugFragment>(Targets[0].Entity);
	auto DirectionTo = [&](const FVector& Pos)
	{
		return (Pos - Origin).GetSafeNormal2D(UE_SMALL_NUMBER, Pawn.Facing);
	};
	const FVector Dir = DirectionTo(First.Position);
	auto Fire = [&](FVector Direction, float Damage, int32 Hits, ELeakDamage Type)
	{
		const ELeakProjectile Projectile = bWolf ? ELeakProjectile::WolfBlade :
			(bSilver ? ELeakProjectile::Tenzin : ELeakProjectile::GuardianRound);
		const double Knockback = Projectile == ELeakProjectile::GuardianRound && Rank == 4 && BurstRemaining == 1 ? 40. : 0.;
		const float FollowUp = bWolf && Rank == 4 ? Combat.Damage(Stats.Damage * 0.25f, ELeakDamage::Arts) : 0.f;
		Bolts.Add({Origin, Direction, Range, Hits, Combat.Damage(Damage, Type), {}, Type, Projectile, Knockback, FollowUp});
	};
	if (!bBurst) Pawn.PlaySlash(bTrueSilver ? Combat.CastDirection : Dir);
	if (!bBurst) Combat.NextSlash = Elapsed + Stats.Cooldown;
	if (Combat.Uses(TEXT("Exusiai")))
	{
		if (!bBurst)
		{
			BurstRemaining = bActive ? 5 : Stats.Count;
			Combat.NextSlash = Elapsed + (bActive ? 0.45 : Stats.Cooldown * 0.88);
		}
		Fire(Dir, Stats.Damage * (bActive ? 1.4f : 1.f), bActive ? 2 : 1, ELeakDamage::Physical);
		--BurstRemaining;
		NextBurstShot = Elapsed + 0.065;
		PlayArenaSound(TEXT("BallistaFire"));
		return;
	}
	if (bW)
	{
		const int32 ShotsThisAttack = Rank == 4 && ++GrenadeCount % 3 == 0 ? 2 : 1;
		const double FlightTime = FMath::Max(0.1, FVector::Dist2D(Origin, First.Position) / 1400.);
		for (int32 I = 0; I < ShotsThisAttack; ++I)
		{
			const double Launch = Elapsed + I * 0.1;
			Grenades.Add({Origin, First.Position, Launch, Launch + FlightTime, Stats.Width, Stats.Damage, Rank >= 3});
		}
		return;
	}
	if (bIfrit)
	{
		FlameStart = Origin;
		FlameEnd = Origin + Dir * Range;
		FlameWidth = Stats.Width;
		FlameUntil = Elapsed + 0.22;
		SlugQuery.ForEachEntityChunk(Context, [&](FMassExecutionContext& Chunk)
		{
			for (auto& Enemy : Chunk.GetMutableFragmentView<FLeakSlugFragment>())
			{
				if (Enemy.Health <= 0.f) continue;
				const FVector Offset = Enemy.Position - Origin;
				const double Along = FVector::DotProduct(Offset, Dir);
				if (Along < 0. || Along > Range || (Offset - Dir * Along).SizeSquared2D() > FMath::Square(Stats.Width / 2.)) continue;
				DamageSlug(Enemy, Combat.Damage(Stats.Damage, ELeakDamage::Arts), Origin);
				// A normal hit must not extend the stronger field debuff.
				Enemy.FlameVulnerableUntil = Elapsed + 4.;
			}
		});
		if (Rank == 4)
		{
			ScorchCenter = FlameEnd;
			ScorchUntil = Elapsed + 1.5;
			NextScorch = Elapsed + 1.;
		}
		PlayArenaSound(TEXT("FireWave"));
		return;
	}
	if (bWolf && bActive)
	{
		const int32 Count = FMath::Min(Targets.Num(), Rank == 4 ? 3 : 2);
		for (int32 I = 0; I < Count; ++I)
			Fire(DirectionTo(Manager.GetFragmentDataChecked<FLeakSlugFragment>(Targets[I].Entity).Position),
				Stats.Damage * 1.8f, MAX_int32, ELeakDamage::Arts);
		return;
	}
	if (!bTrueSilver && Targets[0].Distance > FMath::Square(Stats.Width))
	{
		Fire(Dir, Stats.Damage * 0.8f, Stats.Count, ELeakDamage::Physical);
		if (bSilver && Rank == 4) Fire(Dir.RotateAngleAxis(8., FVector::UpVector), Stats.Damage * 0.8f, 2, ELeakDamage::Physical);
		return;
	}
	SlashOrigin = Origin;
	SlashDirection = bTrueSilver ? Combat.CastDirection : Dir;
	SlashReach = bTrueSilver ? Range : Stats.Width;
	SlashHalfAngle = bTrueSilver ? 60. : 45.;
	SlashVisibleUntil = Elapsed + ULeakVisualConfig::Get().SlashSeconds;
	if (bTrueSilver) Combat.NextSlash = Elapsed + 1.;
	const double MinDot = FMath::Cos(FMath::DegreesToRadians(SlashHalfAngle));
	int32 HitCount = 0;
	for (const auto& Target : Targets)
	{
		auto& Enemy = Manager.GetFragmentDataChecked<FLeakSlugFragment>(Target.Entity);
		if (Target.Distance > FMath::Square(SlashReach) || FVector::DotProduct(DirectionTo(Enemy.Position), SlashDirection) < MinDot) continue;
		DamageSlug(Enemy, Combat.Damage(bTrueSilver ? 42.f : Stats.Damage, ELeakDamage::Physical), Origin, ELeakDamage::Physical);
		if (bWolf)
		{
			Enemy.ApplySpiritualDestruction(Elapsed);
			if (Rank == 4) DamageSlug(Enemy, Combat.Damage(Stats.Damage * 0.25f, ELeakDamage::Arts), Origin);
		}
		if (bTrueSilver && ++HitCount >= 6) break;
	}
	PlayArenaSound(TEXT("SwordSwing"));
}
