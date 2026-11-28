#pragma once

#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "LeakArenaWidget.generated.h"

class ALeakArenaMode;
class UBorder;
class ULeakCombatComponent;
class UOverlay;
class UProgressBar;
class UTextBlock;
class UVerticalBox;

UCLASS()
class ULeakSpawnButton : public UButton
{
	GENERATED_BODY()

public:
	ULeakSpawnButton(const FObjectInitializer& ObjectInitializer);
	void Configure(int32 Count);

private:
	UFUNCTION() void Summon();
	int32 SpawnCount = 0;
};

UCLASS()
class ULeakArenaWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Refresh(const ALeakArenaMode& Mode, const ULeakCombatComponent& Combat);

protected:
	virtual void NativeOnInitialized() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
	UFUNCTION() void First();
	UFUNCTION() void Second();
	UFUNCTION() void Third();
	UFUNCTION() void SwitchMap();
	void Select(int32 Index);

#if !UE_BUILD_SHIPPING
	void BuildDeveloperPanel(UOverlay* Root);
	void RefreshDeveloperPanel(const ALeakArenaMode& Mode);
	int32 LastLiving = INDEX_NONE;
	int32 LastPending = INDEX_NONE;
#endif
	UPROPERTY() TObjectPtr<UBorder> DeveloperPanel;
	UPROPERTY() TObjectPtr<UVerticalBox> SpawnControls;
	UPROPERTY() TObjectPtr<UTextBlock> EnemyCount;
	UPROPERTY() TObjectPtr<UTextBlock> MapButtonLabel;

	UPROPERTY() TObjectPtr<UProgressBar> PlayerHealthBar;
	UPROPERTY() TObjectPtr<UBorder> HudStrip;
	UPROPERTY() TObjectPtr<UTextBlock> Status;
	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> Heading;
	UPROPERTY() TArray<TObjectPtr<UButton>> Buttons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> Captions;
	FString LastStatus;
	FString LoadoutSummary;
	int32 LastState = INDEX_NONE;
	int32 LastRewardRevision = INDEX_NONE;
};
