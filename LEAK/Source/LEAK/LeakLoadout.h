#pragma once

#include "LeakItemConfig.h"

struct FLeakHeldItem
{
	ELeakUpgrade BaseId;
	ELeakUpgrade Id;
	FString Label;
};

struct FLeakLoadout
{
	FLeakLoadout();
	void Initialize(int32 Slots, TConstArrayView<ELeakUpgrade> StartingItems, int32 DamageBonusPercent);
	int32 EffectRank(ELeakItemEffect Effect) const { return Effect < ELeakItemEffect::Count ? EffectRanks[int32(Effect)] : 0; }
	bool HasEffect(ELeakItemEffect Effect) const { return EffectRank(Effect) > 0; }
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
	int32 SlotLimit = 0;
	TMap<ELeakUpgrade, int32> Ranks;
	int32 EffectRanks[int32(ELeakItemEffect::Count)]{};
	void AddRank(ELeakUpgrade Id);
};
