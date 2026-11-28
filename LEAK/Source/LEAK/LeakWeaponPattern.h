#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "LeakWeaponPattern.generated.h"

USTRUCT(BlueprintType)
struct FLeakWeaponStrike
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Center = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) double Radius = 100.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Damage = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bPhysical = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) double SlowSeconds = 0.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Sound;
};

USTRUCT(BlueprintType)
struct FLeakWeaponRank
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) double Interval = 1.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) double TargetRange = 500.;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bCenterOnPlayer = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLeakWeaponStrike Strike;
};

// One instance per equipped item. Blueprints can retain their own state between attacks.
UCLASS(Blueprintable)
class ULeakWeaponPattern : public UObject
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintNativeEvent, Category="LEAK|Weapon")
	TArray<FLeakWeaponStrike> Attack(APawn* Player, int32 Rank, const FLeakWeaponRank& Settings,
		const TArray<FVector>& Targets, double CombatTime);
};
