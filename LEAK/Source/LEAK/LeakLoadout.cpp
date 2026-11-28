#include "LeakLoadout.h"
#include "LeakRunRules.h"
#include "LeakHudConfig.h"

namespace
{
using Item = ELeakUpgrade;
FString RankedName(const FString& Name, int32 Rank)
{
	return FString::Format(*ULeakHudConfig::Get().RankedItem, FStringFormatNamedArguments{{TEXT("name"), Name}, {TEXT("level"), Rank}});
}

int32 CountHeld(const FLeakLoadout& Loadout, const TArray<FLeakPoolEntry>& Items)
{
	int32 Count = 0;
	for (const FLeakPoolEntry& Info : Items)
		if (Loadout.Has(Info.Id)) ++Count;
	return Count;
}
}

FLeakLoadout::FLeakLoadout()
{
	const auto& Rules = LeakRunRules(false);
	Initialize(Rules.Slots, Rules.StartingItems, ULeakItemConfig::Get().SliceDamageBonusPercent);
}

void FLeakLoadout::AddRank(ELeakUpgrade Id)
{
	const int32 RankNow = ++Ranks.FindOrAdd(Id);
	const ELeakItemEffect Effect = ULeakItemConfig::Get().Item(Id).Effect;
	if (Effect == ELeakItemEffect::None || Effect == ELeakItemEffect::Count) return;
	int32& EffectLevel = EffectRanks[int32(Effect)];
	EffectLevel = FMath::Max(EffectLevel, RankNow);
}

void FLeakLoadout::Initialize(int32 Slots, TConstArrayView<ELeakUpgrade> StartingItems, int32 DamageBonusPercent)
{
	SlotLimit = Slots;
	RelicBonusPercent = DamageBonusPercent;
	Ranks.Reset();
	FMemory::Memzero(EffectRanks);
	for (ELeakUpgrade Id : StartingItems)
		if (CanTake(Id)) AddRank(Id);
}

const FLeakSwordStats& FLeakLoadout::Sword() const { return ULeakItemConfig::Get().SwordRanks[EffectRank(ELeakItemEffect::Sword) - 1]; }
const FLeakAltarStats& FLeakLoadout::Altar() const { return ULeakItemConfig::Get().AltarRanks[EffectRank(ELeakItemEffect::Altar) - 1]; }

double FLeakLoadout::ExperiencePickupRadius() const
{
	const auto& Config = ULeakItemConfig::Get();
	return Config.BasePickupRadius + Config.PickupRadiusPerRank * EffectRank(ELeakItemEffect::PickupRadius);
}

const FLeakBoltStats& FLeakLoadout::Ballista() const
{
	const auto& Config = ULeakItemConfig::Get();
	return HasEffect(ELeakItemEffect::Volley) ? Config.Volley : Config.BoltRanks[EffectRank(ELeakItemEffect::Ballista) - 1];
}

bool FLeakLoadout::CanTake(ELeakUpgrade Choice) const
{
	const auto& Config = ULeakItemConfig::Get();
	for (const FLeakRecipe& Recipe : Config.Recipes)
	{
		if (Choice != Recipe.Upgrade) continue;
		const auto* Device = Config.Equipment.FindByPredicate([&](const FLeakPoolEntry& Entry) { return Entry.Id == Recipe.Device; });
		if (Device && Has(Recipe.Device) && !Has(Choice) && Rank(Recipe.Device) >= (Recipe.DeviceRank > 0 ? Recipe.DeviceRank : Config.MaxRank(*Device)) && Rank(Recipe.Relic) >= Recipe.RelicRank) return true;
	}
	for (const FLeakPoolEntry& Info : Config.Equipment)
		if (Choice == Info.Id && Info.Weight > 0 && Config.MaxRank(Info) > 0)
			return Has(Choice) ? Rank(Choice) < Config.MaxRank(Info) : CountHeld(*this, Config.Equipment) < SlotLimit;
	for (const FLeakPoolEntry& Info : Config.Relics)
		if (Choice == Info.Id && Info.Weight > 0 && Config.MaxRank(Info) > 0)
			return Has(Choice) ? Rank(Choice) < Config.MaxRank(Info) : CountHeld(*this, Config.Relics) < SlotLimit;
	return false;
}

bool FLeakLoadout::Take(ELeakUpgrade Choice)
{
	if (!CanTake(Choice)) return false;
	AddRank(Choice);
	return true;
}

bool FLeakLoadout::HasUpgrades(bool bIncludeEvolutions) const
{
	const auto& Config = ULeakItemConfig::Get();
	if (bIncludeEvolutions)
		for (const FLeakRecipe& Recipe : Config.Recipes) if (CanTake(Recipe.Upgrade)) return true;
	for (const FLeakPoolEntry& Info : Config.Equipment) if (CanTake(Info.Id)) return true;
	for (const FLeakPoolEntry& Info : Config.Relics) if (CanTake(Info.Id)) return true;
	return false;
}

TArray<ELeakUpgrade> FLeakLoadout::Evolutions() const
{
	const auto& Config = ULeakItemConfig::Get();
	TArray<ELeakUpgrade> Offers;
	for (const FLeakRecipe& Recipe : Config.Recipes)
		if (CanTake(Recipe.Upgrade)) Offers.AddUnique(Recipe.Upgrade);
	return Offers;
}

TArray<ELeakUpgrade> FLeakLoadout::DrawChest(FRandomStream& Random) const
{
	const auto& Config = ULeakItemConfig::Get();
	TArray<ELeakUpgrade> Eligible = Evolutions();
	if (!Eligible.IsEmpty())
	{
		Eligible.SetNum(FMath::Min(Eligible.Num(), ULeakItemConfig::Get().OfferLimit()));
		return Eligible;
	}
	for (const FLeakPoolEntry& Info : Config.Equipment)
		if (Has(Info.Id) && CanTake(Info.Id)) Eligible.Add(Info.Id);
	if (Eligible.IsEmpty())
	{
		if (Config.Item(Config.ChestFallback).Effect == ELeakItemEffect::Recovery || CanTake(Config.ChestFallback))
			Eligible.Add(Config.ChestFallback);
		return Eligible;
	}
	return {Eligible[Random.RandRange(0, Eligible.Num() - 1)]};
}

TArray<ELeakUpgrade> FLeakLoadout::Draw(bool bIncludeEvolutions, FRandomStream& Random) const
{
	const auto& Config = ULeakItemConfig::Get();
	TArray<ELeakUpgrade> Offers;
	if (bIncludeEvolutions)
	{
		Offers = Evolutions();
		Offers.SetNum(FMath::Min(Offers.Num(), Config.OfferLimit()));
	}
	TArray<FLeakPoolEntry> Pool;
	for (const FLeakPoolEntry& Info : Config.Equipment) if (CanTake(Info.Id)) Pool.Add(Info);
	for (const FLeakPoolEntry& Info : Config.Relics) if (CanTake(Info.Id)) Pool.Add(Info);
	while (Offers.Num() < Config.OfferLimit() && !Pool.IsEmpty())
	{
		int32 Total = 0;
		for (const FLeakPoolEntry& Info : Pool) Total += Info.Weight;
		int32 Roll = Random.RandRange(1, Total);
		for (int32 Index = 0; Index < Pool.Num(); ++Index)
		{
			Roll -= Pool[Index].Weight;
			if (Roll > 0) continue;
			Offers.Add(Pool[Index].Id);
			Pool.RemoveAtSwap(Index);
			break;
		}
	}
	return Offers;
}

FString FLeakLoadout::Describe(ELeakUpgrade Choice) const
{
	const auto& Config = ULeakItemConfig::Get();
	const auto& ItemDef = Config.Item(Choice);
	FStringFormatNamedArguments Args;
	Args.Add(TEXT("name"), ItemDef.Name);
	Args.Add(TEXT("level"), Rank(Choice) + 1);
	Args.Add(TEXT("recipe"), FString());
	for (const FLeakRecipe& Recipe : Config.Recipes)
	{
		if (Choice != Recipe.Device && Choice != Recipe.Relic) continue;
		Args.Add(TEXT("device"), Config.Item(Recipe.Device).Name);
		Args.Add(TEXT("relic"), Config.Item(Recipe.Relic).Name);
		if (Choice == Recipe.Device && Recipe.RelicRank > 0)
			Args.Add(TEXT("recipe"), FString::Format(*Config.DeviceHint, Args));
		if (Choice == Recipe.Relic && Recipe.RelicRank > 0)
			Args.Add(TEXT("recipe"), FString::Format(*Config.RelicHint, Args));
	}

	auto Number = [&](const TCHAR* Key, double Value)
	{
		Args.Add(Key, FString::Printf(TEXT("%g"), Value));
	};
	const int32 Next = Rank(Choice);
	switch (ItemDef.Effect)
	{
	case ELeakItemEffect::Sword:
	{
		const auto& Stats = Config.SwordRanks[Next];
		Number(TEXT("damage"), Stats.Damage);
		Number(TEXT("range"), Stats.Reach / 100.);
		Number(TEXT("angle"), Stats.HalfAngle * 2.);
		Number(TEXT("cooldown"), Stats.Cooldown);
		break;
	}
	case ELeakItemEffect::Altar:
	{
		const auto& Stats = Config.AltarRanks[Next];
		Number(TEXT("damage"), Stats.Damage);
		Number(TEXT("range"), Stats.Radius / 100.);
		Number(TEXT("cooldown"), Stats.Cooldown);
		Args.Add(TEXT("ember"), Next + 1 == Config.EmberUnlockRank ? Config.EmberHint : FString());
		break;
	}
	case ELeakItemEffect::Ballista:
	{
		const auto& Stats = Config.BoltRanks[Next];
		Number(TEXT("damage"), Stats.Damage);
		Number(TEXT("range"), Stats.Range / 100.);
		Number(TEXT("cooldown"), Stats.Cooldown);
		Number(TEXT("pierce"), Stats.Pierce);
		break;
	}
	case ELeakItemEffect::PhysicalBonus:
	case ELeakItemEffect::ArtsBonus:
		Number(TEXT("bonus"), RelicBonusPercent);
		break;
	case ELeakItemEffect::Barrier:
		Number(TEXT("barrier"), Config.MaxBarrier);
		Number(TEXT("interval"), Config.BarrierInterval);
		Number(TEXT("regen"), Config.BarrierRegen);
		break;
	case ELeakItemEffect::ContactArmor:
		Number(TEXT("reduction"), Config.ContactReduction);
		Number(TEXT("invulnerability"), Config.ArmoredInvulnerability);
		break;
	case ELeakItemEffect::Detonation:
		Number(TEXT("damage"), Config.DetonationDamage);
		Number(TEXT("radius"), Config.DetonationRadius / 100.);
		break;
	case ELeakItemEffect::Volley:
		Number(TEXT("damage"), Config.Volley.Damage);
		Number(TEXT("rays"), 2 * Config.VolleySidePairs + 1);
		Number(TEXT("pierce"), Config.Volley.Pierce);
		Args.Add(TEXT("penetration"), Config.Volley.Pierce == MAX_int32 ? Config.UnlimitedPierce : FString::Format(*Config.LimitedPierce, Args));
		break;
	case ELeakItemEffect::PickupRadius:
		Number(TEXT("current"), ExperiencePickupRadius() / 100.);
		Number(TEXT("next"), (Config.BasePickupRadius + Config.PickupRadiusPerRank * FMath::Max(Next + 1, EffectRank(ItemDef.Effect))) / 100.);
		break;
	case ELeakItemEffect::SkillCharge:
		Number(TEXT("charge"), FMath::RoundToInt(Config.SkillChargeBonus * 100.));
		Number(TEXT("cooldown"), FMath::RoundToInt(Config.DeviceCooldownReduction * 100.));
		break;
	case ELeakItemEffect::RecordSkillCharge:
		Number(TEXT("instant"), Config.InstantSkillChargePercent);
		Number(TEXT("charge"), Config.RecordSkillCharge);
		break;
	case ELeakItemEffect::Recovery:
		Number(TEXT("heal"), Config.RecoveryHealth);
		break;
	default: break;
	}
	const FString Title = ItemDef.CardTitle.IsEmpty() ? ItemDef.Name : FString::Format(*ItemDef.CardTitle, Args);
	return ItemDef.Description.IsEmpty() ? Title : Title + TEXT("\n") + FString::Format(*ItemDef.Description, Args);
}

const FString& FLeakLoadout::IconAsset(ELeakUpgrade Choice)
{
	const auto& Config = ULeakItemConfig::Get();
	const FString& Icon = Config.Item(Choice).Icon;
	if (!Icon.IsEmpty()) return Icon;
	for (const FLeakRecipe& Recipe : Config.Recipes)
		if (Recipe.Upgrade == Choice) return Config.Item(Recipe.Device).Icon;
	return Icon;
}

TArray<FLeakHeldItem> FLeakLoadout::HeldEquipment() const
{
	const auto& Config = ULeakItemConfig::Get();
	TArray<FLeakHeldItem> Weapons;
	for (const FLeakPoolEntry& Entry : Config.Equipment)
	{
		if (!Has(Entry.Id)) continue;
		Item Display = Entry.Id;
		for (const FLeakRecipe& Recipe : Config.Recipes)
			if (Recipe.Device == Entry.Id && Has(Recipe.Upgrade)) Display = Recipe.Upgrade;
		Weapons.Add({Display, RankedName(Config.Item(Display).Name, Rank(Entry.Id))});
	}
	return Weapons;
}

TArray<FLeakHeldItem> FLeakLoadout::HeldRelics() const
{
	const auto& Config = ULeakItemConfig::Get();
	TArray<FLeakHeldItem> Collectibles;
	for (const FLeakPoolEntry& Entry : Config.Relics)
	{
		if (!Has(Entry.Id)) continue;
		const FString& Name = Config.Item(Entry.Id).Name;
		Collectibles.Add({Entry.Id, Config.MaxRank(Entry) == 1 ? Name : RankedName(Name, Rank(Entry.Id))});
	}
	return Collectibles;
}

FString FLeakLoadout::Summary() const
{
	const auto Weapons = HeldEquipment();
	const auto Collectibles = HeldRelics();
	auto Label = [](const FLeakHeldItem& Entry) -> const FString& { return Entry.Label; };
	const auto& Hud = ULeakHudConfig::Get();
	auto Group = [&](const FString& Name, const TArray<FLeakHeldItem>& Items)
	{
		const FString Count = FString::Format(*Hud.InventoryCount, FStringFormatNamedArguments{
			{TEXT("group"), Name}, {TEXT("count"), Items.Num()}, {TEXT("slots"), SlotLimit}});
		return Count + TEXT("　") + (Items.IsEmpty() ? Hud.EmptyInventory : FString::JoinBy(Items, TEXT("　"), Label));
	};
	return Group(Hud.EquipmentLabel, Weapons) + TEXT("\n") + Group(Hud.RelicsLabel, Collectibles);
}
