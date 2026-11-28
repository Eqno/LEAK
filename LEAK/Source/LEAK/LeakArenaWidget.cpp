#include "LeakArenaWidget.h"

#include "LeakArenaMode.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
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
	Status = WidgetTree->ConstructWidget<UTextBlock>();
	Status->SetFontSize(17);
	Strip->SetContent(Status);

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
	const FString XP = Combat.AvailableUpgrades().IsEmpty() ? TEXT("已满级") : FString::Printf(TEXT("%d/%d"), Combat.Experience, Combat.ExperienceNeeded());
	const FString Line = FString::Printf(TEXT("撤离 %d:%02d     生命 %.0f     击杀 %d\n等级 %d     经验 %s     日冕重烈 %s"),
		Remaining / 60, Remaining % 60, Combat.Health, Mode.KillCount(), Combat.Level, *XP, *Skill);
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
		Heading->SetText(FText::FromString(TEXT("补给抵达 · 选择一项强化")));
	else
	{
		const FString Summary = FString::Printf(TEXT("%s\n生存 %.1f 秒　击杀 %d\n制式军刀　放热器 Lv.%d%s%s"),
			Mode.State() == ELeakRunState::Victory ? TEXT("撤离成功") : TEXT("行动失败"), Mode.Time(), Mode.KillCount(),
			Combat.HeaterLevel, Combat.bHasBlade ? TEXT("　锈蚀刀片") : TEXT(""), Combat.bHasRiotGear ? TEXT("　制式防暴用具") : TEXT(""));
		Heading->SetText(FText::FromString(Summary));
	}
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		const bool bVisible = bSupply ? Mode.Choices().IsValidIndex(Index) : Index == 0;
		Buttons[Index]->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bVisible) continue;
		FString Label = TEXT("重新开始");
		if (bSupply)
		{
			switch (Mode.Choices()[Index])
			{
			case ELeakUpgrade::Heater:
				if (Combat.HeaterLevel == 1) Label = TEXT("放热器 Lv.2　半径 3.2 米，移动留下余烬");
				else if (Combat.HeaterLevel == 2) Label = TEXT("放热器 Lv.3　冷却缩短至 7 秒");
				else Label = TEXT("放热器 Lv.4　半径扩大至 3.8 米");
				break;
			case ELeakUpgrade::Blade: Label = TEXT("锈蚀刀片　物理伤害 +50%"); break;
			case ELeakUpgrade::RiotGear: Label = TEXT("制式防暴用具　法术伤害 +50%"); break;
			}
		}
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
