#include "LeakItemConfig.h"

const ULeakItemConfig& ULeakItemConfig::Get()
{
	return *GetDefault<ULeakItemConfig>();
}

const FLeakItemArt& ULeakItemConfig::Item(FName Id) const
{
	const auto* Art = Items.FindByPredicate([Id](const FLeakItemArt& Row) { return Row.Id == Id; });
	if (!Art)
		UE_LOG(LogTemp, Fatal, TEXT("Missing item %s in DefaultLeakItems.ini"), *Id.ToString());
	return *Art;
}

int32 ULeakItemConfig::MaxRank(const FLeakPoolEntry& Entry) const
{
	const auto& Definition = Item(Entry.Id);
	if (!Definition.WeaponRanks.IsEmpty() && Definition.Effect == ELeakItemEffect::None)
		return Definition.WeaponRanks.Num();
	switch (Definition.Effect)
	{
	case ELeakItemEffect::Sword: return SwordRanks.Num();
	case ELeakItemEffect::Altar: return AltarRanks.Num();
	case ELeakItemEffect::Ballista: return BoltRanks.Num();
	default: return Entry.MaxRank;
	}
}

int32 ULeakItemConfig::RequiredDeviceRank(const FLeakRecipe& Recipe) const
{
	const auto* Device = Equipment.FindByPredicate([&](const FLeakPoolEntry& Entry) { return Entry.Id == Recipe.Device; });
	if (!Device) return INDEX_NONE;
	return FMath::Max(1, Recipe.DeviceRank > 0 ? Recipe.DeviceRank : MaxRank(*Device));
}
