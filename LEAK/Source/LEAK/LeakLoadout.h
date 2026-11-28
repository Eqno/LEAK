#pragma once

#include "LeakItemConfig.h"

struct FLeakHeldItem
{
	FName BaseId;
	FName Id;
	FString Label;
};

struct FLeakLoadout
{
	FLeakLoadout();
	void Initialize(int32 Slots, TConstArrayView<FName> StartingItems, int32 DamageBonusPercent, FName Weapon = TEXT("Sword"));
	int32 EffectRank(ELeakItemEffect Effect) const { return Effect < ELeakItemEffect::Count ? EffectRanks[int32(Effect)] : 0; }
	bool HasEffect(ELeakItemEffect Effect) const { return EffectRank(Effect) > 0; }
	int32 RelicBonusPercent = 0;
	int32 Rank(FName Item) const { return Ranks.FindRef(Item); }
	bool Has(FName Item) const { return Ranks.Contains(Item); }
	const FLeakSwordStats& Sword() const;
	const FLeakAltarStats& Altar() const;
	const FLeakBoltStats& Ballista() const;
	double ExperiencePickupRadius() const;
	bool CanTake(FName Item) const;
	bool Take(FName Item);
	bool HasUpgrades(bool bIncludeEvolutions = true) const;
	TArray<FName> Evolutions() const;
	TArray<FName> Draw(bool bIncludeEvolutions, FRandomStream& Random) const;
	TArray<FName> DrawChest(FRandomStream& Random) const;
	FString Describe(FName Choice) const;
	static const FString& IconAsset(FName Choice);
	TArray<FLeakHeldItem> HeldEquipment() const;
	TArray<FLeakHeldItem> HeldRelics() const;
	int32 Slots() const { return SlotLimit; }
	FString Summary() const;

private:
	FName PrimaryWeapon = TEXT("Sword");
	int32 SlotLimit = 0;
	TMap<FName, int32> Ranks;
	int32 EffectRanks[int32(ELeakItemEffect::Count)]{};
	void AddRank(FName Id);
};
