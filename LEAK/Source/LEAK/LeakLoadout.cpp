#include "LeakLoadout.h"

namespace
{
using Item = ELeakUpgrade;
struct FLeakLoadoutItemInfo
{
	Item Id;
	const TCHAR* Name;
	const TCHAR* Effect;
	int32 Weight;
	int32 MaxRank = 1;
};

constexpr FLeakLoadoutItemInfo Equipment[] = {
	{Item::Sword, TEXT("长剑"), TEXT(""), 2, 4},
	{Item::Heater, TEXT("源石祭坛"), TEXT("进阶需要制式防暴用具"), 2, 4},
	{Item::Ballista, TEXT("弩炮"), TEXT("进阶需要锈蚀刀片"), 2, 4}
};
constexpr FLeakLoadoutItemInfo Relics[] = {
	{Item::Blade, TEXT("锈蚀刀片"), TEXT("弩炮进阶配方"), 2},
	{Item::RiotGear, TEXT("制式防暴用具"), TEXT("源石祭坛进阶配方"), 2},
	{Item::LivingArmor, TEXT("活木甲"), TEXT("获得 45 点屏障，每连续 30 秒未受击回复 15 点"), 1},
	{Item::SteamArmor, TEXT("老旧的蒸汽甲胄"), TEXT("接触伤害 -3，受击无敌延长至 0.85 秒"), 2},
	{Item::CloudTotem, TEXT("移云者图腾"), TEXT("作战记录拾取半径"), 1, 3}
};
struct FRecipe
{
	Item Upgrade, Device, Relic;
	const TCHAR* Name;
	const TCHAR* Effect;
};
constexpr FRecipe Recipes[] = {
	{Item::PulseDetonation, Item::Heater, Item::RiotGear, TEXT("源石祭坛·脉冲引爆"), TEXT("脉冲波引爆活性源石，对周围 1.1 米造成 12 点法术伤害并减速")},
	{Item::PiercingVolley, Item::Ballista, Item::Blade, TEXT("弩炮·穿甲齐射"), TEXT("齐射 3 支弩矢，每支 52 点物理伤害，贯穿整条弹道")}
};
constexpr FLeakSwordStats SwordRanks[] = {{0.90, 260., 50., 18.f}, {0.90, 290., 55., 22.f}, {0.78, 290., 55., 26.f}, {0.72, 320., 60., 32.f}};
constexpr FLeakAltarStats AltarRanks[] = {{8., 260., 24.f}, {8., 320., 24.f}, {7., 320., 28.f}, {7., 380., 32.f}};
constexpr FLeakBoltStats BoltRanks[] = {{2.4, 750., 3, 24.f}, {2.2, 850., 4, 30.f}, {2.0, 900., 6, 36.f}, {1.8, 1000., 8, 44.f}};
constexpr FLeakBoltStats Volley{1.8, 1000., MAX_int32, 52.f};

constexpr double PickupRadiusAtRank(int32 Rank) { return 150. + 60. * Rank; }

template <SIZE_T N>
int32 CountHeld(const FLeakLoadout& Loadout, const FLeakLoadoutItemInfo (&Items)[N])
{
	int32 Count = 0;
	for (const FLeakLoadoutItemInfo& Info : Items)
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

const FLeakSwordStats& FLeakLoadout::Sword() const { return SwordRanks[Rank(Item::Sword) - 1]; }
const FLeakAltarStats& FLeakLoadout::Altar() const { return AltarRanks[Rank(Item::Heater) - 1]; }
double FLeakLoadout::ExperiencePickupRadius() const { return PickupRadiusAtRank(Rank(Item::CloudTotem)); }
const FLeakBoltStats& FLeakLoadout::Ballista() const
{
	check(Has(Item::Ballista));
	return Has(Item::PiercingVolley) ? Volley : BoltRanks[Rank(Item::Ballista) - 1];
}

bool FLeakLoadout::CanTake(ELeakUpgrade Choice) const
{
	for (const FRecipe& Recipe : Recipes)
		if (Choice == Recipe.Upgrade)
			return !Has(Choice) && Rank(Recipe.Device) == 4 && Has(Recipe.Relic);
	for (const FLeakLoadoutItemInfo& Info : Equipment)
		if (Choice == Info.Id)
			return Has(Choice) ? Rank(Choice) < Info.MaxRank : CountHeld(*this, Equipment) < SlotLimit;
	for (const FLeakLoadoutItemInfo& Info : Relics)
		if (Choice == Info.Id)
			return Has(Choice) ? Rank(Choice) < Info.MaxRank : CountHeld(*this, Relics) < SlotLimit;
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
	if (bIncludeEvolutions)
		for (const FRecipe& Recipe : Recipes) if (CanTake(Recipe.Upgrade)) return true;
	for (const FLeakLoadoutItemInfo& Info : Equipment) if (CanTake(Info.Id)) return true;
	for (const FLeakLoadoutItemInfo& Info : Relics) if (CanTake(Info.Id)) return true;
	return false;
}

TArray<ELeakUpgrade> FLeakLoadout::Evolutions() const
{
	TArray<ELeakUpgrade> Offers;
	for (const FRecipe& Recipe : Recipes)
		if (CanTake(Recipe.Upgrade)) Offers.Add(Recipe.Upgrade);
	return Offers;
}

TArray<ELeakUpgrade> FLeakLoadout::DrawChest(FRandomStream& Random) const
{
	TArray<ELeakUpgrade> Eligible = Evolutions();
	if (!Eligible.IsEmpty()) return Eligible;
	for (const FLeakLoadoutItemInfo& Info : Equipment)
		if (Has(Info.Id) && CanTake(Info.Id)) Eligible.Add(Info.Id);
	if (Eligible.IsEmpty()) return {Item::Recovery};
	return {Eligible[Random.RandRange(0, Eligible.Num() - 1)]};
}

TArray<ELeakUpgrade> FLeakLoadout::Draw(bool bIncludeEvolutions, FRandomStream& Random) const
{
	TArray<ELeakUpgrade> Offers;
	if (bIncludeEvolutions) Offers = Evolutions();
	TArray<FLeakLoadoutItemInfo> Pool;
	for (const FLeakLoadoutItemInfo& Info : Equipment) if (CanTake(Info.Id)) Pool.Add(Info);
	for (const FLeakLoadoutItemInfo& Info : Relics) if (CanTake(Info.Id)) Pool.Add(Info);
	while (Offers.Num() < 3 && !Pool.IsEmpty())
	{
		int32 Total = 0;
		for (const FLeakLoadoutItemInfo& Info : Pool) Total += Info.Weight;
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
	if (Choice == Item::Recovery) return TEXT("战地补给　回复 25 点生命");
	for (const FRecipe& Recipe : Recipes)
		if (Choice == Recipe.Upgrade) return FString::Printf(TEXT("进阶　%s\n%s"), Recipe.Name, Recipe.Effect);
	for (const FLeakLoadoutItemInfo& Info : Relics)
	{
		if (Choice != Info.Id) continue;
		if (Choice == Item::CloudTotem)
			return FString::Printf(TEXT("藏品　%s Lv.%d\n%s %.1f → %.1f 米"), Info.Name, Rank(Choice) + 1, Info.Effect,
				ExperiencePickupRadius() / 100., PickupRadiusAtRank(Rank(Choice) + 1) / 100.);
		if (Choice == Item::Blade || Choice == Item::RiotGear)
			return FString::Printf(TEXT("藏品　%s\n%s伤害 +%d%% · %s"), Info.Name,
				Choice == Item::Blade ? TEXT("物理") : TEXT("法术"), RelicBonusPercent, Info.Effect);
		return FString::Printf(TEXT("藏品　%s\n%s"), Info.Name, Info.Effect);
	}
	for (const FLeakLoadoutItemInfo& Info : Equipment)
	{
		if (Choice != Info.Id) continue;
		const int32 Next = Rank(Choice);
		check(Next < 4);
		FString Stats;
		if (Choice == Item::Sword)
		{
			const auto& S = SwordRanks[Next];
			Stats = FString::Printf(TEXT("%.0f 物理伤害 · %.2f 秒 · %.1f 米 / %.0f°"), S.Damage, S.Cooldown, S.Reach / 100., S.HalfAngle * 2.);
		}
		else if (Choice == Item::Heater)
		{
			const auto& S = AltarRanks[Next];
			Stats = FString::Printf(TEXT("%.0f 法术伤害 · %.1f 秒 · 半径 %.1f 米"), S.Damage, S.Cooldown, S.Radius / 100.);
			if (Next == 1) Stats += TEXT(" · 移动留下活性源石");
		}
		else
		{
			const auto& S = BoltRanks[Next];
			Stats = FString::Printf(TEXT("%.0f 物理伤害 · %.1f 秒 · %.1f 米 · 贯穿 %d 名"), S.Damage, S.Cooldown, S.Range / 100., S.Pierce);
		}
		return FString::Printf(TEXT("%s Lv.%d　%s\n%s"), Info.Name, Next + 1, Info.Effect, *Stats);
	}
	return {};
}

FString FLeakLoadout::Summary() const
{
	TArray<FString> Weapons, Collectibles;
	for (const FLeakLoadoutItemInfo& Info : Equipment)
	{
		if (!Has(Info.Id)) continue;
		const TCHAR* Name = Info.Name;
		for (const FRecipe& Recipe : Recipes)
			if (Recipe.Device == Info.Id && Has(Recipe.Upgrade)) Name = Recipe.Name;
		Weapons.Add(FString::Printf(TEXT("%s Lv.%d"), Name, Rank(Info.Id)));
	}
	for (const FLeakLoadoutItemInfo& Info : Relics)
		if (Has(Info.Id))
			Collectibles.Add(Info.MaxRank == 1 ? FString(Info.Name) : FString::Printf(TEXT("%s Lv.%d"), Info.Name, Rank(Info.Id)));
	return FString::Printf(TEXT("装备 %d/%d　%s\n藏品 %d/%d　%s"), Weapons.Num(), SlotLimit, *FString::Join(Weapons, TEXT("　")),
		Collectibles.Num(), SlotLimit, Collectibles.IsEmpty() ? TEXT("无") : *FString::Join(Collectibles, TEXT("　")));
}
