#pragma once

#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Styling/SlateBrush.h"
#include "LeakArenaWidget.generated.h"

class ALeakArenaMode;
class ULeakArenaWidget;
class UBorder;
class UImage;
class ULeakCombatComponent;
class UOverlay;
class UProgressBar;
class UTextBlock;
class UVerticalBox;
struct FLeakLoadout;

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
class ULeakChoiceButton : public UButton
{
	GENERATED_BODY()

public:
	void Configure(ULeakArenaWidget* Widget, int32 Index);

private:
	UFUNCTION() void Choose();
	UPROPERTY() TObjectPtr<ULeakArenaWidget> Arena;
	int32 ChoiceIndex = INDEX_NONE;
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
	friend class ULeakChoiceButton;
	UFUNCTION() void SwitchMap();
	void Select(int32 Index);
	void FillInventory(UVerticalBox* Box, const FLeakLoadout& Loadout);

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
	UPROPERTY() TObjectPtr<UProgressBar> PlayerExperienceBar;
	UPROPERTY() TObjectPtr<UBorder> HudStrip;
	UPROPERTY() TObjectPtr<UTextBlock> WaveStatus;
	UPROPERTY() TObjectPtr<UTextBlock> Clock;
	UPROPERTY() TObjectPtr<UTextBlock> HealthValue;
	UPROPERTY() TObjectPtr<UTextBlock> LevelLabel;
	UPROPERTY() TObjectPtr<UTextBlock> ExperienceValue;
	UPROPERTY() TObjectPtr<UTextBlock> SkillStatus;
	UPROPERTY() TObjectPtr<UImage> SkillIcon;
	UPROPERTY() FSlateBrush SkillReadyMarker;
	UPROPERTY() TObjectPtr<UBorder> InventoryPanel;
	UPROPERTY() TObjectPtr<UVerticalBox> HudInventory;
	UPROPERTY() TObjectPtr<UVerticalBox> ResultInventory;
	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> Heading;
	UPROPERTY() TArray<TObjectPtr<UButton>> Buttons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> Captions;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> ChoiceDetails;
	UPROPERTY() TArray<TObjectPtr<UImage>> ChoiceIcons;
	int32 LastState = INDEX_NONE;
	int32 LastRewardRevision = INDEX_NONE;
};
