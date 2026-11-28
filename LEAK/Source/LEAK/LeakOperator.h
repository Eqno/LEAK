#pragma once

#include "LeakItemConfig.h"
#include "LeakOperator.generated.h"

USTRUCT()
struct FLeakPrimaryRank
{
	GENERATED_BODY()
	UPROPERTY() double Cooldown = 1.;
	UPROPERTY() double Range = 400.;
	UPROPERTY() double Width = 0.;
	UPROPERTY() float Damage = 0.f;
	UPROPERTY() int32 Count = 1;
};

USTRUCT(BlueprintType)
struct FLeakOperator
{
	GENERATED_BODY()
	UPROPERTY() FName Id = TEXT("Talulah");
	UPROPERTY() FString Name;
	UPROPERTY() FString Role;
	UPROPERTY() FName Weapon = TEXT("Sword");
	UPROPERTY(EditAnywhere) FString Rig;
	UPROPERTY() float Health = 100.f;
	UPROPERTY() double Speed = 500.;
	UPROPERTY() FLeakSkillConfig Special;
	UPROPERTY() TArray<FLeakPrimaryRank> Ranks;

	bool IsTalulah() const { return Id == TEXT("Talulah"); }
	const FLeakSkillConfig& Skill() const { return IsTalulah() ? ULeakItemConfig::Get().Skill : Special; }
	FString Portrait() const
	{
		if (IsTalulah()) return ULeakItemConfig::Get().PortraitIcon;
		const FString Asset = TEXT("T_") + Id.ToString() + TEXT("Portrait");
		return TEXT("/Game/UI/Loadout/") + Asset + TEXT(".") + Asset;
	}
	FName ResolveItem(FName Item) const { return Item == TEXT("Sword") ? Weapon : Item; }
};

UCLASS(Config=LeakArena, DefaultConfig)
class ULeakOperatorConfig : public UObject
{
	GENERATED_BODY()
public:
	static const ULeakOperatorConfig& Get() { return *GetDefault<ULeakOperatorConfig>(); }
	const FLeakOperator* Find(FName Id) const
	{
		return Roster.FindByPredicate([Id](const FLeakOperator& Row) { return Row.Id == Id; });
	}
	UPROPERTY(Config, EditAnywhere) TArray<FLeakOperator> Roster;
};
