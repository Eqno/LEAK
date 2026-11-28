#pragma once

#include "CoreMinimal.h"

enum class ELeakUpgrade : uint8
{
	Sword, Heater, Ballista, Blade, RiotGear, LivingArmor, SteamArmor, PulseDetonation, PiercingVolley, Recovery, CloudTotem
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
	void Initialize(int32 Slots, bool bStartsWithAltar, int32 DamageBonusPercent);
	int32 RelicBonusPercent = 50;
	static constexpr float MaxBarrier = 45.f;
	int32 Rank(ELeakUpgrade Item) const { return Ranks.FindRef(Item); }
	bool Has(ELeakUpgrade Item) const { return Ranks.Contains(Item); }
	const FLeakSwordStats& Sword() const;
	const FLeakAltarStats& Altar() const;
	const FLeakBoltStats& Ballista() const;
	double ExperiencePickupRadius() const;
	bool CanTake(ELeakUpgrade Item) const;
	bool Take(ELeakUpgrade Item);
	bool HasUpgrades(bool bIncludeEvolutions = true) const;
	TArray<ELeakUpgrade> Evolutions() const;
	TArray<ELeakUpgrade> Draw(bool bIncludeEvolutions, FRandomStream& Random) const;
	TArray<ELeakUpgrade> DrawChest(FRandomStream& Random) const;
	FString Describe(ELeakUpgrade Choice) const;
	FString Summary() const;

private:
	int32 SlotLimit = 3;
	TMap<ELeakUpgrade, int32> Ranks{{ELeakUpgrade::Sword, 1}, {ELeakUpgrade::Heater, 1}};
};
