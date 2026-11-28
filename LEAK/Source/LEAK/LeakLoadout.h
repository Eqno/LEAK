#pragma once

#include "LeakItemConfig.h"

struct FLeakHeldItem
{
	ELeakUpgrade Id;
	FString Label;
};

struct FLeakLoadout
{
	void Initialize(int32 Slots, bool bStartsWithAltar, int32 DamageBonusPercent);
	int32 RelicBonusPercent = ULeakItemConfig::Get().SliceDamageBonusPercent;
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
	static const FString& IconAsset(ELeakUpgrade Choice);
	TArray<FLeakHeldItem> HeldEquipment() const;
	TArray<FLeakHeldItem> HeldRelics() const;
	int32 Slots() const { return SlotLimit; }
	FString Summary() const;

private:
	int32 SlotLimit = 3;
	TMap<ELeakUpgrade, int32> Ranks{{ELeakUpgrade::Sword, 1}, {ELeakUpgrade::Heater, 1}};
};
