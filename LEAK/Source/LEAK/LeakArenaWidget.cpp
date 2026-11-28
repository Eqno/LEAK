#include "LeakArenaWidget.h"

#include "LeakArenaMode.h"
#include "LeakSnowfieldComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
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
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElementTypes.h"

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
	HudStrip = Strip;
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
	UButton* MapButton = WidgetTree->ConstructWidget<UButton>();
	MapButtonLabel = WidgetTree->ConstructWidget<UTextBlock>();
	MapButtonLabel->SetFontSize(16);
	MapButtonLabel->SetColorAndOpacity(FSlateColor(FLinearColor(0.02f, 0.04f, 0.055f)));
	if (const auto* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>())
		MapButtonLabel->SetText(FText::FromString(FString::Printf(TEXT("切换到%s"), Mode->GetSnowfield()->NextMapName())));
	MapButton->SetContent(MapButtonLabel);
	MapButton->OnClicked.AddDynamic(this, &ULeakArenaWidget::SwitchMap);
	SpawnControls->AddChildToVerticalBox(MapButton)->SetPadding(FMargin(0, 6, 0, 0));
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

void ULeakArenaWidget::SwitchMap()
{
#if !UE_BUILD_SHIPPING
	auto* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>();
	if (!Mode || !Mode->IsDeveloperPanelOpen() || Mode->State() != ELeakRunState::Combat) return;
	if (Mode->SwitchDeveloperMap())
		MapButtonLabel->SetText(FText::FromString(FString::Printf(TEXT("切换到%s"), Mode->GetSnowfield()->NextMapName())));
	else
		MapButtonLabel->SetText(FText::FromString(TEXT("地图资源未就绪 · 重试")));
	UWidgetBlueprintLibrary::SetFocusToGameViewport();
#endif
}

void ULeakArenaWidget::Refresh(const ALeakArenaMode& Mode, const ULeakCombatComponent& Combat)
{
#if !UE_BUILD_SHIPPING
	RefreshDeveloperPanel(Mode);
#endif
	const int32 Remaining = FMath::CeilToInt(Mode.Duration() - Mode.Time());
	const int32 Charge = FMath::Clamp(FMath::FloorToInt(60. - (Combat.SkillReadyAt - Mode.Time())), 0, 60);
	const FString Skill = Combat.IsCasting() ? TEXT("施放中") : Charge == 60 ? TEXT("就绪 · 空格施放") : FString::Printf(TEXT("%d/60"), Charge);
	if (LastRewardRevision != Mode.RewardRevision)
	{
		LoadoutSummary = Combat.Loadout.Summary();
	}
	const FString XP = Mode.SupplyExhausted() ? TEXT("升级已满") : FString::Printf(TEXT("%d/%d"), Combat.Experience, Combat.ExperienceNeeded());
	const FString Barrier = Combat.Loadout.Has(ELeakUpgrade::LivingArmor)
		? FString::Printf(TEXT("　屏障 %.0f/%.0f"), Combat.Barrier, FLeakLoadout::MaxBarrier) : FString();
	PlayerHealthBar->SetPercent(FMath::Clamp(Combat.Health / Combat.MaxHealth, 0.f, 1.f));
	const FString Line = FString::Printf(TEXT("%s　剩余 %d:%02d　击杀 %d\n生命 %.0f/%.0f%s　等级 %d　作战记录 %s　日冕重烈 %s\n%s"),
		Mode.Wave().Name, Remaining / 60, Remaining % 60, Mode.KillCount(), Combat.Health, Combat.MaxHealth, *Barrier, Combat.Level, *XP, *Skill, *LoadoutSummary);
	if (Line != LastStatus)
	{
		LastStatus = Line;
		Status->SetText(FText::FromString(Line));
	}
	if (LastState == int32(Mode.State()) && LastRewardRevision == Mode.RewardRevision) return;
	LastState = int32(Mode.State());
	LastRewardRevision = Mode.RewardRevision;
	const bool bSelect = Mode.State() == ELeakRunState::SelectMode;
	HudStrip->SetVisibility(bSelect ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	if (Mode.State() == ELeakRunState::Combat)
	{
		Panel->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	Panel->SetVisibility(ESlateVisibility::Visible);
	const bool bSupply = Mode.State() == ELeakRunState::Supply || Mode.State() == ELeakRunState::Chest;
	if (bSelect)
		Heading->SetText(FText::FromString(TEXT("萨米雪林 · 选择作战")));
	else if (Mode.State() == ELeakRunState::Chest)
		Heading->SetText(FText::FromString(TEXT("战备补给箱 · 领取一项奖励")));
	else if (bSupply)
		Heading->SetText(FText::FromString(TEXT("战备选择 · 选择一项强化")));
	else
	{
		const FString Evolution = Mode.FirstEvolution < 0. ? FString() : FString::Printf(TEXT("\n首次进阶 %d:%02d"),
			int32(Mode.FirstEvolution) / 60, int32(Mode.FirstEvolution) % 60);
		const FString Summary = FString::Printf(TEXT("%s\n生存 %.1f 秒　击杀 %d%s\n%s"),
			Mode.State() == ELeakRunState::Victory ? TEXT("作战完成") : TEXT("作战失败"), Mode.Time(), Mode.KillCount(), *Evolution, *LoadoutSummary);
		Heading->SetText(FText::FromString(Summary));
	}
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		const bool bVisible = bSelect ? Index < 2 : bSupply ? Mode.Choices().IsValidIndex(Index) : Index == 0;
		Buttons[Index]->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bVisible) continue;
		FString Label = TEXT("重新开始");
		if (bSelect) Label = Index == 0 ? TEXT("8 分钟作战") : TEXT("90 秒切片");
		else if (bSupply) Label = Combat.Loadout.Describe(Mode.Choices()[Index]);
		Captions[Index]->SetText(FText::FromString(Label));
	}
}

void ULeakArenaWidget::Select(int32 Index)
{
	if (ALeakArenaMode* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>())
	{
		if (Mode->State() == ELeakRunState::SelectMode && Index < 2) Mode->StartRun(Index == 0);
		else if (Mode->State() == ELeakRunState::Supply || Mode->State() == ELeakRunState::Chest) Mode->ChooseUpgrade(Index);
		else if (Index == 0) Mode->RestartRun();
	}
}

void ULeakArenaWidget::First() { Select(0); }
void ULeakArenaWidget::Second() { Select(1); }
void ULeakArenaWidget::Third() { Select(2); }

int32 ULeakArenaWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	Layer = Super::NativePaint(Args, Geometry, Cull, Elements, Layer, Style, bEnabled);
	const APlayerController* PC = GetOwningPlayer();
	const ALeakArenaMode* Mode = PC ? PC->GetWorld()->GetAuthGameMode<ALeakArenaMode>() : nullptr;
	if (!Mode || Mode->State() != ELeakRunState::Combat || !Mode->Rules().bEliteChests) return Layer;
	const FVector2f Half = FVector2f(Geometry.GetLocalSize()) * 0.5f;
	const FVector2f Bounds = Half - FVector2f(15.f, 15.f);
	if (Bounds.X <= 0.f || Bounds.Y <= 0.f) return Layer;
	++Layer;
	auto Draw = [&](TArray<FVector2f> Points, FLinearColor Color)
	{
		FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Color, true, 3.f);
	};
	const FVector2f Directions[] = {{0,-1}, {1,0}, {0,1}, {-1,0}};
	auto Arrow = [&](FVector2f Tip, FVector2f Dir, FLinearColor Color)
	{
		const FVector2f Base = Tip - Dir * 12.f;
		const FVector2f Side(-Dir.Y * 7.f, Dir.X * 7.f);
		Draw({Base - Side, Tip, Base + Side}, Color);
	};
	for (int32 Edge : Mode->EntryEdges())
	{
		const FVector2f Dir = Directions[Edge];
		Arrow(Half + Dir * Bounds - Dir * 8.f, -Dir, FLinearColor(1.f, 0.12f, 0.07f));
	}
	int32 Width, Height;
	PC->GetViewportSize(Width, Height);
	if (Width <= 0 || Height <= 0) return Layer;
	const FLinearColor Gold(1.f, 0.73f, 0.08f);
	for (const FVector& Chest : Mode->ChestLocations())
	{
		FVector2D Screen;
		if (!PC->ProjectWorldLocationToScreen(Chest, Screen)) continue;
		const FVector2f Delta(float(Screen.X / Width * 2. - 1.) * Half.X, float(Screen.Y / Height * 2. - 1.) * Half.Y);
		const float Ratio = FMath::Max(FMath::Abs(Delta.X) / Bounds.X, FMath::Abs(Delta.Y) / Bounds.Y);
		if (Ratio > 1.f) Arrow(Half + Delta / Ratio, Delta.GetSafeNormal(), Gold);
		else
		{
			const FVector2f P = Half + Delta, X(10.f, 0.f), Y(0.f, 10.f);
			Draw({P-X, P-Y, P+X, P+Y, P-X}, Gold);
		}
	}
	return Layer;
}
