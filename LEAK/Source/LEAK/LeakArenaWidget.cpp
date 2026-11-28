#include "LeakArenaWidget.h"

#include "LeakArenaMode.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"

ULeakSpawnButton::ULeakSpawnButton(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InitIsFocusable(false);
}

void ULeakSpawnButton::Configure(int32 Count)
{
	SpawnCount = Count;
	OnClicked.AddUniqueDynamic(this, &ULeakSpawnButton::Summon);
}

void ULeakSpawnButton::Summon()
{
#if !UE_BUILD_SHIPPING
	if (ALeakArenaMode* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>())
		Mode->QueueDeveloperSpawns(SpawnCount);
#endif
}

void ULeakArenaWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = Root;
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	UBorder* Strip = WidgetTree->ConstructWidget<UBorder>();
	Strip->SetBrushColor(FLinearColor(0.015f, 0.035f, 0.05f, 0.92f));
	Strip->SetPadding(FMargin(16, 10));
	UOverlaySlot* HudSlot = Root->AddChildToOverlay(Strip);
	HudSlot->SetHorizontalAlignment(HAlign_Left);
	HudSlot->SetVerticalAlignment(VAlign_Top);
	HudSlot->SetPadding(FMargin(18));
	UVerticalBox* Hud = WidgetTree->ConstructWidget<UVerticalBox>();
	Strip->SetContent(Hud);
	USizeBox* HealthBarSize = WidgetTree->ConstructWidget<USizeBox>();
	HealthBarSize->SetWidthOverride(240.f);
	HealthBarSize->SetHeightOverride(14.f);
	UVerticalBoxSlot* HealthSlot = Hud->AddChildToVerticalBox(HealthBarSize);
	HealthSlot->SetHorizontalAlignment(HAlign_Left);
	HealthSlot->SetPadding(FMargin(0, 0, 0, 4));
	PlayerHealthBar = WidgetTree->ConstructWidget<UProgressBar>();
	PlayerHealthBar->SetFillColorAndOpacity(FLinearColor(0.85f, 0.08f, 0.07f));
	HealthBarSize->SetContent(PlayerHealthBar);
	Status = WidgetTree->ConstructWidget<UTextBlock>();
	Status->SetFontSize(17);
	Hud->AddChildToVerticalBox(Status);

	Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.055f, 0.97f));
	Panel->SetPadding(FMargin(26, 20));
	UOverlaySlot* Center = Root->AddChildToOverlay(Panel);
	Center->SetHorizontalAlignment(HAlign_Center);
	Center->SetVerticalAlignment(VAlign_Center);
	UVerticalBox* Menu = WidgetTree->ConstructWidget<UVerticalBox>();
	Panel->SetContent(Menu);
	Heading = WidgetTree->ConstructWidget<UTextBlock>();
	Heading->SetFontSize(22);
	Menu->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0, 0, 0, 12));
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>();
		UTextBlock* Caption = WidgetTree->ConstructWidget<UTextBlock>();
		Caption->SetFontSize(16);
		Caption->SetColorAndOpacity(FSlateColor(FLinearColor(0.02f, 0.04f, 0.055f)));
		Button->SetContent(Caption);
		Menu->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 4));
		Buttons.Add(Button);
		Captions.Add(Caption);
	}
	Buttons[0]->OnClicked.AddDynamic(this, &ULeakArenaWidget::First);
	Buttons[1]->OnClicked.AddDynamic(this, &ULeakArenaWidget::Second);
	Buttons[2]->OnClicked.AddDynamic(this, &ULeakArenaWidget::Third);
	Panel->SetVisibility(ESlateVisibility::Collapsed);
#if !UE_BUILD_SHIPPING
	BuildDeveloperPanel(Root);
#endif
}

#if !UE_BUILD_SHIPPING
void ULeakArenaWidget::BuildDeveloperPanel(UOverlay* Root)
{
	DeveloperPanel = WidgetTree->ConstructWidget<UBorder>();
	DeveloperPanel->SetPadding(FMargin(16, 10));
	DeveloperPanel->SetBrushColor(FLinearColor(0.015f, 0.035f, 0.05f, 0.92f));
	UOverlaySlot* DeveloperSlot = Root->AddChildToOverlay(DeveloperPanel);
	DeveloperSlot->SetHorizontalAlignment(HAlign_Right);
	DeveloperSlot->SetVerticalAlignment(VAlign_Top);
	DeveloperSlot->SetPadding(FMargin(18));

	UVerticalBox* Menu = WidgetTree->ConstructWidget<UVerticalBox>();
	DeveloperPanel->SetContent(Menu);
	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>();
	Title->SetFontSize(16);
	Title->SetText(FText::FromString(TEXT("T　开发者面板")));
	Menu->AddChildToVerticalBox(Title);
	SpawnControls = WidgetTree->ConstructWidget<UVerticalBox>();
	Menu->AddChildToVerticalBox(SpawnControls);
	SpawnControls->SetVisibility(ESlateVisibility::Collapsed);
	EnemyCount = WidgetTree->ConstructWidget<UTextBlock>();
	EnemyCount->SetFontSize(14);
	SpawnControls->AddChildToVerticalBox(EnemyCount)->SetPadding(FMargin(0, 8));
	for (const int32 Count : {10, 100, 250, 500, 1000, 5000, 10000})
	{
		ULeakSpawnButton* Button = WidgetTree->ConstructWidget<ULeakSpawnButton>();
		Button->Configure(Count);
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetFontSize(16);
		Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.02f, 0.04f, 0.055f)));
		Label->SetText(FText::FromString(FString::Printf(TEXT("召唤 %d 只源石虫"), Count)));
		Button->SetContent(Label);
		SpawnControls->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 3));
	}
}

void ULeakArenaWidget::RefreshDeveloperPanel(const ALeakArenaMode& Mode)
{
	const bool bCombat = Mode.State() == ELeakRunState::Combat;
	DeveloperPanel->SetVisibility(bCombat ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	const bool bOpen = bCombat && Mode.IsDeveloperPanelOpen();
	SpawnControls->SetVisibility(bOpen ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bOpen) return;
	const int32 Living = Mode.LivingEnemyCount();
	const int32 Pending = Mode.PendingEnemyCount();
	if (Living == LastLiving && Pending == LastPending) return;
	LastLiving = Living;
	LastPending = Pending;
	EnemyCount->SetText(FText::FromString(FString::Printf(TEXT("存活 %d　待生成 %d"), Living, Pending)));
}
#endif

void ULeakArenaWidget::Refresh(const ALeakArenaMode& Mode, const ULeakCombatComponent& Combat)
{
#if !UE_BUILD_SHIPPING
	RefreshDeveloperPanel(Mode);
#endif
	const int32 Remaining = FMath::CeilToInt(Mode.Duration - Mode.Time());
	const int32 Charge = FMath::Clamp(FMath::FloorToInt(60. - (Combat.SkillReadyAt - Mode.Time())), 0, 60);
	const FString Skill = Combat.IsCasting() ? TEXT("施放中") : Charge == 60 ? TEXT("就绪 · 空格施放") : FString::Printf(TEXT("%d/60"), Charge);
	if (LastLevel != Combat.Level)
	{
		LoadoutSummary = Combat.Loadout.Summary();
		bLoadoutComplete = !Combat.Loadout.HasUpgrades();
	}
	const FString XP = bLoadoutComplete ? TEXT("战备已满") : FString::Printf(TEXT("%d/%d"), Combat.Experience, Combat.ExperienceNeeded());
	const FString Barrier = Combat.Loadout.Has(ELeakUpgrade::LivingArmor)
		? FString::Printf(TEXT("　屏障 %.0f/%.0f"), Combat.Barrier, FLeakLoadout::MaxBarrier) : FString();
	PlayerHealthBar->SetPercent(FMath::Clamp(Combat.Health / Combat.MaxHealth, 0.f, 1.f));
	const FString Line = FString::Printf(TEXT("生命 %.0f/%.0f%s　作战倒计时 %d:%02d　击杀 %d\n等级 %d　作战记录 %s　日冕重烈 %s\n%s"),
		Combat.Health, Combat.MaxHealth, *Barrier, Remaining / 60, Remaining % 60, Mode.KillCount(), Combat.Level, *XP, *Skill, *LoadoutSummary);
	if (Line != LastStatus)
	{
		LastStatus = Line;
		Status->SetText(FText::FromString(Line));
	}
	if (LastState == int32(Mode.State()) && LastLevel == Combat.Level) return;
	LastState = int32(Mode.State());
	LastLevel = Combat.Level;
	if (Mode.State() == ELeakRunState::Combat)
	{
		Panel->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	Panel->SetVisibility(ESlateVisibility::Visible);
	const bool bSupply = Mode.State() == ELeakRunState::Supply;
	if (bSupply)
		Heading->SetText(FText::FromString(TEXT("战备选择 · 选择一项强化")));
	else
	{
		const FString Summary = FString::Printf(TEXT("%s\n生存 %.1f 秒　击杀 %d\n%s"),
			Mode.State() == ELeakRunState::Victory ? TEXT("作战完成") : TEXT("作战失败"), Mode.Time(), Mode.KillCount(), *LoadoutSummary);
		Heading->SetText(FText::FromString(Summary));
	}
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		const bool bVisible = bSupply ? Mode.Choices().IsValidIndex(Index) : Index == 0;
		Buttons[Index]->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bVisible) continue;
		const FString Label = bSupply ? Combat.Loadout.Describe(Mode.Choices()[Index]) : FString(TEXT("重新开始"));
		Captions[Index]->SetText(FText::FromString(Label));
	}
}

void ULeakArenaWidget::Select(int32 Index)
{
	if (ALeakArenaMode* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>())
	{
		if (Mode->State() == ELeakRunState::Supply) Mode->ChooseUpgrade(Index);
		else if (Index == 0) Mode->RestartRun();
	}
}

void ULeakArenaWidget::First() { Select(0); }
void ULeakArenaWidget::Second() { Select(1); }
void ULeakArenaWidget::Third() { Select(2); }
