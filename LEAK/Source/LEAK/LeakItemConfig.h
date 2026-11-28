#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "LeakItemConfig.generated.h"

UENUM()
enum class ELeakUpgrade : uint8
{
	Sword, Heater, Ballista, Blade, RiotGear, LivingArmor, SteamArmor, PulseDetonation, PiercingVolley, Recovery, CloudTotem,
	GuardianGun, Flamethrower, CaneSword, GrenadeLauncher, WolfFangs, JammerMine, FrostCrystal, StunDevice,
	OriginiumBomb, Gramophone, HeatPump, CityArtillery, LightningRod, WaterCannon, Drone, BrokenHalberd,
	BrokenCrossbow, BrokenStaff, NobleRapier, SilverFork, BrilliantLament, CivilizationsLegacy, RootBeer, GaulishCoin,
	FowlPate, DreamEssence, SiracusanWrath, Chalice, Marionette, PainfulJoy,
	HandOfThunder, MedicineStick, HandOfReturn, KingsCrown, KingsLance, KingsArmor
};

UENUM()
enum class ELeakItemEffect : uint8
{
	None, Sword, Altar, Ballista, PhysicalBonus, ArtsBonus, Barrier, ContactArmor, Detonation, Volley, Recovery, PickupRadius, SkillCharge, RecordSkillCharge, Count
};

USTRUCT()
struct FLeakItemArt
{
	GENERATED_BODY()

	UPROPERTY() ELeakUpgrade Id = ELeakUpgrade::Sword;
	UPROPERTY() FString Name;
	UPROPERTY() FString Icon;
	UPROPERTY() ELeakItemEffect Effect = ELeakItemEffect::None;
	UPROPERTY() FString CardTitle;
	UPROPERTY() FString Description;
};

USTRUCT()
struct FLeakPoolEntry
{
	GENERATED_BODY()

	UPROPERTY() ELeakUpgrade Id = ELeakUpgrade::Sword;
	UPROPERTY() int32 Weight = 1;
	UPROPERTY() int32 MaxRank = 1;
};

USTRUCT()
struct FLeakRecipe
{
	GENERATED_BODY()

	UPROPERTY() ELeakUpgrade Upgrade = ELeakUpgrade::PulseDetonation;
	UPROPERTY() ELeakUpgrade Device = ELeakUpgrade::Heater;
	UPROPERTY() ELeakUpgrade Relic = ELeakUpgrade::RiotGear;
	// Zero device rank means the last configured level. A zero relic rank makes the relic optional.
	UPROPERTY() int32 DeviceRank = 0;
	UPROPERTY() int32 RelicRank = 1;
};

USTRUCT()
struct FLeakSwordStats
{
	GENERATED_BODY()

	UPROPERTY() double Cooldown = 0.;
	UPROPERTY() double Reach = 0.;
	UPROPERTY() double HalfAngle = 0.;
	UPROPERTY() float Damage = 0.f;
};

USTRUCT()
struct FLeakAltarStats
{
	GENERATED_BODY()

	UPROPERTY() double Cooldown = 0.;
	UPROPERTY() double Radius = 0.;
	UPROPERTY() float Damage = 0.f;
};

USTRUCT()
struct FLeakBoltStats
{
	GENERATED_BODY()

	UPROPERTY() double Cooldown = 0.;
	UPROPERTY() double Range = 0.;
	UPROPERTY() int32 Pierce = 0;
	UPROPERTY() float Damage = 0.f;
};

USTRUCT()
struct FLeakFireWave
{
	GENERATED_BODY()

	UPROPERTY() double Time = 0.;
	UPROPERTY() int32 Rays = 0;
};

USTRUCT()
struct FLeakSkillConfig
{
	GENERATED_BODY()

	UPROPERTY() FString Name;
	UPROPERTY() FString Icon;
	UPROPERTY() double InitialCooldown = 0.;
	UPROPERTY() int32 ChargeSeconds = 0;
	UPROPERTY() double Duration = 0.;
	UPROPERTY() double RayAngle = 0.;
	UPROPERTY() double Range = 0.;
	UPROPERTY() double Speed = 0.;
	UPROPERTY() double BlastRadius = 0.;
	UPROPERTY() float Damage = 0.f;
};

UCLASS(Config=LeakItems, DefaultConfig)
class ULeakItemConfig : public UObject
{
	GENERATED_BODY()

public:
	static const ULeakItemConfig& Get();
	const FLeakItemArt& Item(ELeakUpgrade Id) const;
	int32 MaxRank(const FLeakPoolEntry& Entry) const;
	int32 OfferLimit() const { return FMath::Clamp(ChoicesPerOffer, 1, FMath::Max(1, Items.Num())); }
	UPROPERTY(Config) int32 ChoicesPerOffer;
	UPROPERTY(Config) ELeakUpgrade ChestFallback;
	UPROPERTY(Config) int32 EvolutionWaitLevels;
	UPROPERTY(Config) FString DeviceHint;
	UPROPERTY(Config) FString RelicHint;
	UPROPERTY(Config) FString EmberHint;
	UPROPERTY(Config) FString UnlimitedPierce;
	UPROPERTY(Config) FString LimitedPierce;

	UPROPERTY(Config) TArray<FLeakItemArt> Items;
	UPROPERTY(Config) TArray<FLeakPoolEntry> Equipment;
	UPROPERTY(Config) TArray<FLeakPoolEntry> Relics;
	UPROPERTY(Config) TArray<FLeakRecipe> Recipes;
	UPROPERTY(Config) TArray<FLeakSwordStats> SwordRanks;
	UPROPERTY(Config) TArray<FLeakAltarStats> AltarRanks;
	UPROPERTY(Config) TArray<FLeakBoltStats> BoltRanks;
	UPROPERTY(Config) FLeakBoltStats Volley;
	UPROPERTY(Config) FString PortraitIcon;
	UPROPERTY(Config) FString RecordIcon;
	UPROPERTY(Config) FLeakSkillConfig Skill;
	UPROPERTY(Config) TArray<FLeakFireWave> FireWaves;

	UPROPERTY(Config) double WarningSeconds;
	UPROPERTY(Config) double WaveSeconds;
	UPROPERTY(Config) int32 EmberUnlockRank;
	UPROPERTY(Config) double EmberInterval;
	UPROPERTY(Config) double EmberLifetime;
	UPROPERTY(Config) double SlowMultiplier;
	UPROPERTY(Config) double SlowSeconds;
	UPROPERTY(Config) double DetonationRadius;
	UPROPERTY(Config) float DetonationDamage;
	UPROPERTY(Config) double BoltSpeed;
	UPROPERTY(Config) int32 VolleySidePairs;
	UPROPERTY(Config) double VolleyAngleStep;
	UPROPERTY(Config) float MaxBarrier;
	UPROPERTY(Config) float BarrierRegen;
	UPROPERTY(Config) double BarrierInterval;
	UPROPERTY(Config) double ContactInvulnerability;
	UPROPERTY(Config) double ArmoredInvulnerability;
	UPROPERTY(Config) float ContactReduction;
	UPROPERTY(Config) float MinimumContactDamage;
	UPROPERTY(Config) double BasePickupRadius;
	UPROPERTY(Config) double PickupRadiusPerRank;
	UPROPERTY(Config) double SkillChargeBonus;
	UPROPERTY(Config) double DeviceCooldownReduction;
	UPROPERTY(Config) int32 InstantSkillChargePercent;
	UPROPERTY(Config) double RecordSkillCharge;
	UPROPERTY(Config) float RecoveryHealth;
	UPROPERTY(Config) int32 SliceDamageBonusPercent;
	UPROPERTY(Config) int32 FullDamageBonusPercent;
};
