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
	switch (Entry.Id)
	{
	case ELeakUpgrade::Sword: return SwordRanks.Num();
	case ELeakUpgrade::Heater: return AltarRanks.Num();
	case ELeakUpgrade::Ballista: return BoltRanks.Num();
	default: return Entry.MaxRank;
	}
}
