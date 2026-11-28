#pragma once

#include "LeakLoadout.h"

enum class ELeakEntryPattern : uint8 { Surround, Front, AlternateSides, AllSides, Pincer };

struct FLeakWave
{
	double Start, Interval;
	int32 Batch;
	ELeakEntryPattern Pattern;
	int32 HoundEvery;
	const TCHAR* Name;
};

struct FLeakRunRules
{
	double Duration;
	int32 Slots, EnemyLimit, RelicBonusPercent;
	bool bStartsWithAltar, bEliteChests;
	TConstArrayView<ELeakUpgrade> FirstOffer;
	TConstArrayView<FLeakWave> Waves;
};

inline const FLeakRunRules& LeakRunRules(bool bFull)
{
	using Item = ELeakUpgrade;
	using Pattern = ELeakEntryPattern;
	static constexpr Item SliceFirst[] = {Item::Heater, Item::Blade, Item::RiotGear};
	static constexpr Item FullFirst[] = {Item::Heater, Item::Ballista, Item::Sword};
	static constexpr FLeakWave SliceWaves[] = {{0., 1.5, 4, Pattern::Surround, 0, TEXT("验证切片")}};
	static constexpr FLeakWave FullWaves[] = {
		{0.,   1.8, 3, Pattern::Front,          0, TEXT("林间接敌")},
		{60.,  1.5, 4, Pattern::Front,          0, TEXT("侧翼增援")},
		{180., 1.4, 5, Pattern::AlternateSides, 0, TEXT("两翼交替")},
		{300., 1.3, 6, Pattern::AllSides,       0, TEXT("四面合围")},
		{420., 1.2, 7, Pattern::Pincer,         3, TEXT("猎狗夹击")}
	};
	static const FLeakRunRules Slice{90., 3, 300, ULeakItemConfig::Get().SliceDamageBonusPercent, true, false, SliceFirst, SliceWaves};
	static const FLeakRunRules Full{480., 4, 300, ULeakItemConfig::Get().FullDamageBonusPercent, false, true, FullFirst, FullWaves};
	return bFull ? Full : Slice;
}
