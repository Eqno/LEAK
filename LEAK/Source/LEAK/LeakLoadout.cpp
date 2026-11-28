#include "LeakLoadout.h"

namespace
{
using Item = ELeakUpgrade;
int32 CountHeld(const FLeakLoadout& Loadout, const TArray<FLeakPoolEntry>& Items)
{
	int32 Count = 0;
	for (const FLeakPoolEntry& Info : Items)
		if (Loadout.Has(Info.Id)) ++Count;
	return Count;
}
}

void FLeakLoadout::Initialize(int32 Slots, bool bStartsWithAltar, int32 DamageBonusPercent)
{
	SlotLimit = Slots;
	RelicBonusPercent = DamageBonusPercent;
	Ranks.Reset();
	Ranks.Add(Item::Sword, 1);
	if (bStartsWithAltar) Ranks.Add(Item::Heater, 1);
}

const FLeakSwordStats& FLeakLoadout::Sword() const { return ULeakItemConfig::Get().SwordRanks[Rank(Item::Sword) - 1]; }
const FLeakAltarStats& FLeakLoadout::Altar() const { return ULeakItemConfig::Get().AltarRanks[Rank(Item::Heater) - 1]; }

double FLeakLoadout::ExperiencePickupRadius() const
{
	const auto& Config = ULeakItemConfig::Get();
	return Config.BasePickupRadius + Config.PickupRadiusPerRank * Rank(Item::CloudTotem);
}

const FLeakBoltStats& FLeakLoadout::Ballista() const
{
	const auto& Config = ULeakItemConfig::Get();
	return Has(Item::PiercingVolley) ? Config.Volley : Config.BoltRanks[Rank(Item::Ballista) - 1];
}

bool FLeakLoadout::CanTake(ELeakUpgrade Choice) const
{
	const auto& Config = ULeakItemConfig::Get();
	for (const FLeakRecipe& Recipe : Config.Recipes)
	{
		if (Choice != Recipe.Upgrade) continue;
		const auto* Device = Config.Equipment.FindByPredicate([&](const FLeakPoolEntry& Entry) { return Entry.Id == Recipe.Device; });
		return Device && !Has(Choice) && Rank(Recipe.Device) == Config.MaxRank(*Device) && Has(Recipe.Relic);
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
	++Ranks.FindOrAdd(Choice);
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
		if (CanTake(Recipe.Upgrade)) Offers.Add(Recipe.Upgrade);
	return Offers;
}

TArray<ELeakUpgrade> FLeakLoadout::DrawChest(FRandomStream& Random) const
{
	const auto& Config = ULeakItemConfig::Get();
	TArray<ELeakUpgrade> Eligible = Evolutions();
	if (!Eligible.IsEmpty()) return Eligible;
	for (const FLeakPoolEntry& Info : Config.Equipment)
		if (Has(Info.Id) && CanTake(Info.Id)) Eligible.Add(Info.Id);
	if (Eligible.IsEmpty()) return {Item::Recovery};
	return {Eligible[Random.RandRange(0, Eligible.Num() - 1)]};
}

TArray<ELeakUpgrade> FLeakLoadout::Draw(bool bIncludeEvolutions, FRandomStream& Random) const
{
	const auto& Config = ULeakItemConfig::Get();
	TArray<ELeakUpgrade> Offers;
	if (bIncludeEvolutions) Offers = Evolutions();
	TArray<FLeakPoolEntry> Pool;
	for (const FLeakPoolEntry& Info : Config.Equipment) if (CanTake(Info.Id)) Pool.Add(Info);
	for (const FLeakPoolEntry& Info : Config.Relics) if (CanTake(Info.Id)) Pool.Add(Info);
	while (Offers.Num() < 3 && !Pool.IsEmpty())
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
	const FString& Name = Config.Item(Choice).Name;
	if (Choice == Item::Recovery)
		return FString::Printf(TEXT("%s　回复 %g 点生命"), *Name, Config.RecoveryHealth);

	FString RecipeHint;
	for (const FLeakRecipe& Recipe : Config.Recipes)
	{
		if (Recipe.Device == Choice)
			RecipeHint = FString::Printf(TEXT("进阶需要%s"), *Config.Item(Recipe.Relic).Name);
		if (Recipe.Relic == Choice)
			RecipeHint = FString::Printf(TEXT("%s进阶配方"), *Config.Item(Recipe.Device).Name);
	}

	const int32 Next = Rank(Choice);
	FString Stats;
	switch (Choice)
	{
	case Item::LivingArmor:
		Stats = FString::Printf(TEXT("获得 %g 点屏障，每连续 %g 秒未受击回复 %g 点"), Config.MaxBarrier, Config.BarrierInterval, Config.BarrierRegen);
		break;
	case Item::SteamArmor:
		Stats = FString::Printf(TEXT("接触伤害 -%g，受击无敌延长至 %g 秒"), Config.ContactReduction, Config.ArmoredInvulnerability);
		break;
	case Item::Blade:
	case Item::RiotGear:
		Stats = FString::Printf(TEXT("%s伤害 +%d%% · %s"), Choice == Item::Blade ? TEXT("物理") : TEXT("法术"), RelicBonusPercent, *RecipeHint);
		break;
	case Item::CloudTotem:
		return FString::Printf(TEXT("藏品　%s Lv.%d\n作战记录拾取半径 %g → %g 米"), *Name, Next + 1,
			ExperiencePickupRadius() / 100., (ExperiencePickupRadius() + Config.PickupRadiusPerRank) / 100.);
	case Item::PulseDetonation:
		return FString::Printf(TEXT("进阶　%s\n脉冲波引爆活性源石，对周围 %g 米造成 %g 点法术伤害并减速"),
			*Name, Config.DetonationRadius / 100., Config.DetonationDamage);
	case Item::PiercingVolley:
	{
		const FString Pierce = Config.Volley.Pierce == MAX_int32 ? TEXT("贯穿整条弹道") : FString::Printf(TEXT("贯穿 %d 名"), Config.Volley.Pierce);
		return FString::Printf(TEXT("进阶　%s\n齐射 %d 支弩矢，每支 %g 点物理伤害，%s"), *Name, 2 * Config.VolleySidePairs + 1, Config.Volley.Damage, *Pierce);
	}
	case Item::Sword:
	{
		const auto& S = Config.SwordRanks[Next];
		Stats = FString::Printf(TEXT("%g 物理伤害 · %.2f 秒 · %g 米 / %g°"), S.Damage, S.Cooldown, S.Reach / 100., S.HalfAngle * 2.);
		break;
	}
	case Item::Heater:
	{
		const auto& S = Config.AltarRanks[Next];
		Stats = FString::Printf(TEXT("%g 法术伤害 · %g 秒 · 半径 %g 米"), S.Damage, S.Cooldown, S.Radius / 100.);
		if (Next + 1 == Config.EmberUnlockRank) Stats += TEXT(" · 移动留下活性源石");
		break;
	}
	case Item::Ballista:
	{
		const auto& S = Config.BoltRanks[Next];
		Stats = FString::Printf(TEXT("%g 物理伤害 · %g 秒 · %g 米 · 贯穿 %d 名"), S.Damage, S.Cooldown, S.Range / 100., S.Pierce);
		break;
	}
	default: return Name;
	}
	if (Config.Equipment.ContainsByPredicate([Choice](const FLeakPoolEntry& Entry) { return Entry.Id == Choice; }))
		return FString::Printf(TEXT("%s Lv.%d　%s\n%s"), *Name, Next + 1, *RecipeHint, *Stats);
	return FString::Printf(TEXT("藏品　%s\n%s"), *Name, *Stats);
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
		Weapons.Add({Display, FString::Printf(TEXT("%s Lv.%d"), *Config.Item(Display).Name, Rank(Entry.Id))});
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
		Collectibles.Add({Entry.Id, Entry.MaxRank == 1 ? Name : FString::Printf(TEXT("%s Lv.%d"), *Name, Rank(Entry.Id))});
	}
	return Collectibles;
}

FString FLeakLoadout::Summary() const
{
	const auto Weapons = HeldEquipment();
	const auto Collectibles = HeldRelics();
	auto Label = [](const FLeakHeldItem& Entry) -> const FString& { return Entry.Label; };
	return FString::Printf(TEXT("装备 %d/%d　%s\n藏品 %d/%d　%s"), Weapons.Num(), SlotLimit, *FString::JoinBy(Weapons, TEXT("　"), Label),
		Collectibles.Num(), SlotLimit, Collectibles.IsEmpty() ? TEXT("无") : *FString::JoinBy(Collectibles, TEXT("　"), Label));
}
