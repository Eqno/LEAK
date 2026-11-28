#include "LeakWeaponPattern.h"

TArray<FLeakWeaponStrike> ULeakWeaponPattern::Attack_Implementation(APawn* Player, int32 Rank,
	const FLeakWeaponRank& Settings, const TArray<FVector>& Targets, double CombatTime)
{
	if (!Player || Targets.IsEmpty()) return {};
	FLeakWeaponStrike Strike = Settings.Strike;
	const FVector Origin = Player->GetActorLocation();
	Strike.Center += Origin;
	if (!Settings.bCenterOnPlayer)
	{
		const FVector* Nearest = &Targets[0];
		for (const FVector& Target : Targets)
			if (FVector::DistSquared2D(Origin, Target) < FVector::DistSquared2D(Origin, *Nearest)) Nearest = &Target;
		Strike.Center = *Nearest + Settings.Strike.Center;
	}
	return {Strike};
}
