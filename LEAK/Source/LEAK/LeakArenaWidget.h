#pragma once

#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Styling/SlateBrush.h"
#include "LeakArenaWidget.generated.h"

class ALeakArenaMode;
class ULeakArenaWidget;
class UBorder;
class UComboBoxString;
class UWidgetSwitcher;
class UImage;
class UHorizontalBox;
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
	void Configure(FSimpleDelegate InAction);

private:
	UFUNCTION() void Choose();
	FSimpleDelegate Action;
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
	UFUNCTION() void SwitchMap();
	void Select(int32 Index);
	enum class ETerminalPage : uint8 { Home, Stages, Operators };
	void BuildMainMenu(int32 MapIndex, ETerminalPage InitialPage);
	void ShowTerminalPage(ETerminalPage Page);
	void ChooseOperator(FName Id);
	void DeployStage(FName ModeId);
	TWeakObjectPtr<UWidgetSwitcher> TerminalPages;
	TWeakObjectPtr<UComboBoxString> StagePicker;
	TWeakObjectPtr<UTextBlock> StageError;
	TWeakObjectPtr<UWidget> HomeFocus;
	TWeakObjectPtr<UWidget> OperatorFocus;
	UPROPERTY() TObjectPtr<UBorder> MainMenu;
	void RefreshInventory(const FLeakLoadout& Loadout, bool bAnimate);
	void FillCardRecipes(UVerticalBox* Box, const FLeakLoadout& Loadout, FName Choice);
	void UpdateInventoryFeedback();
	struct FInventoryTile
	{
		TWeakObjectPtr<UBorder> Frame;
		FName DisplayId{};
		int32 Rank = 0;
		double FeedbackStart = -1.;
		bool bFadeIcon = false;
	};
	TMap<FName, FInventoryTile> InventoryTiles;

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
	UPROPERTY() TObjectPtr<UTextBlock> BarrierLabel;
	UPROPERTY() TObjectPtr<UTextBlock> SkillStatus;
	UPROPERTY() TObjectPtr<UImage> Portrait;
	FName DisplayedOperator;
	UPROPERTY() TObjectPtr<UImage> SkillIcon;
	UPROPERTY() FSlateBrush SkillReadyMarker;
	UPROPERTY() TObjectPtr<UHorizontalBox> EquipmentRow;
	UPROPERTY() TObjectPtr<UHorizontalBox> RelicRow;
	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> Heading;
	UPROPERTY() TArray<TObjectPtr<UButton>> Buttons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> Captions;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> ChoiceDetails;
	UPROPERTY() TArray<TObjectPtr<UVerticalBox>> ChoiceRecipes;
	UPROPERTY() TArray<TObjectPtr<UImage>> ChoiceIcons;
	int32 LastState = INDEX_NONE;
	int32 LastRewardRevision = INDEX_NONE;
};
