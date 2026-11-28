#pragma once

#include "CoreMinimal.h"

enum class ELeakUpgrade : uint8
{
	Sword, Heater, Ballista, Blade, RiotGear, LivingArmor, SteamArmor, PulseDetonation, PiercingVolley
};

struct FLeakSwordStats
{
	double Cooldown, Reach, HalfAngle;
	float Damage;
};

struct FLeakAltarStats
{
	double Cooldown, Radius;
	float Damage;
};

struct FLeakBoltStats
{
	double Cooldown, Range;
	int32 Pierce;
	float Damage;
};

struct FLeakLoadout
{
	static constexpr int32 SlotLimit = 3;
	static constexpr float MaxBarrier = 45.f;
	int32 Rank(ELeakUpgrade Item) const { return Ranks.FindRef(Item); }
	bool Has(ELeakUpgrade Item) const { return Ranks.Contains(Item); }
	const FLeakSwordStats& Sword() const;
	const FLeakAltarStats& Altar() const;
	const FLeakBoltStats& Ballista() const;
	bool CanTake(ELeakUpgrade Item) const;
	bool Take(ELeakUpgrade Item);
	bool HasUpgrades() const;
	TArray<ELeakUpgrade> Draw(bool bFirstSupply, FRandomStream& Random) const;
	FString Describe(ELeakUpgrade Choice) const;
	FString Summary() const;

private:
	TMap<ELeakUpgrade, int32> Ranks{{ELeakUpgrade::Sword, 1}, {ELeakUpgrade::Heater, 1}};
};
