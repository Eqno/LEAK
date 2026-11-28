#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "LeakVisualConfig.generated.h"

USTRUCT()
struct FLeakDartLayer
{
	GENERATED_BODY()
	UPROPERTY() double Back = 0.;
	UPROPERTY() double Side = 0.;
	UPROPERTY() double Length = 0.;
	UPROPERTY() double Shoulder = 0.;
	UPROPERTY() double HalfWidth = 0.;
	UPROPERTY() double FlickerLength = 0.;
	UPROPERTY() FName Nose;
	UPROPERTY() FName Edge;
	UPROPERTY() FName Tail;
	UPROPERTY() float EdgeAlpha = 1.f;
	UPROPERTY() float TailAlpha = 1.f;
};

UCLASS(Config=LeakVisuals, DefaultConfig)
class ULeakVisualConfig : public UObject
{
	GENERATED_BODY()
public:
	static const ULeakVisualConfig& Get() { return *GetDefault<ULeakVisualConfig>(); }
	FLinearColor Tint(FName Id) const
	{
		const auto* Color = Palette.Find(Id);
		return Color ? *Color : FLinearColor::White;
	}

	UPROPERTY(Config) TMap<FName, FLinearColor> Palette;
	UPROPERTY(Config) TArray<FLeakDartLayer> FireLayers;
	UPROPERTY(Config) TArray<FLeakDartLayer> BoltLayers;
	UPROPERTY(Config) FVector BoltFinTail;
	UPROPERTY(Config) double BoltFinRoot;
	UPROPERTY(Config) double BoltFinShoulder;
	UPROPERTY(Config) double BoltFinHalfWidth;
	UPROPERTY(Config) double FlickerRate;
	UPROPERTY(Config) double FlickerDirectionPhase;
	UPROPERTY(Config) double SlashSeconds;
	UPROPERTY(Config) double FlashSeconds;
	UPROPERTY(Config) double SlashWidth;
	UPROPERTY(Config) double SlashTipWidth;
	UPROPERTY(Config) double SlashReachFraction;
	UPROPERTY(Config) int32 SlashSegments;
	UPROPERTY(Config) int32 RingSegments;
};
