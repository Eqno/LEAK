#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UObject/SoftObjectPtr.h"
#include "LeakAudioConfig.generated.h"

class USoundBase;

class USoundAttenuation;

USTRUCT()
struct FLeakSoundSettings
{
	GENERATED_BODY()

	UPROPERTY() FName Event;
	UPROPERTY() FName Trigger;
	UPROPERTY() FName RequiredItem;
	UPROPERTY() int32 MinLevel = 0;
	UPROPERTY() TSoftObjectPtr<USoundBase> Asset;
	UPROPERTY() bool bSpatial = false;
	UPROPERTY() TSoftObjectPtr<USoundAttenuation> Attenuation;
	UPROPERTY() float Pitch = 1.f;
	UPROPERTY() float Volume = 1.f;
	UPROPERTY() double MinInterval = 0.;
};

UCLASS(Config=LeakAudio, DefaultConfig)
class ULeakAudioConfig : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config) FName MenuMusic;
	UPROPERTY(Config) float MusicVolume = 0.32f;
	UPROPERTY(Config) TArray<FLeakSoundSettings> Sounds;
};
