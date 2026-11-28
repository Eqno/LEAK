#include "LeakItemConfig.h"

const ULeakItemConfig& ULeakItemConfig::Get()
{
	return *GetDefault<ULeakItemConfig>();
}

const FLeakItemArt& ULeakItemConfig::Item(ELeakUpgrade Id) const
{
	const auto* Art = Items.FindByPredicate([Id](const FLeakItemArt& Row) { return Row.Id == Id; });
	if (!Art)
		UE_LOG(LogTemp, Fatal, TEXT("Missing item %d in DefaultLeakItems.ini"), int32(Id));
	return *Art;
}

int32 ULeakItemConfig::MaxRank(const FLeakPoolEntry& Entry) const
{
	switch (Item(Entry.Id).Effect)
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
