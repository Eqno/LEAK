#include "LeakArenaWidget.h"

#include "LeakArenaMode.h"
#include "LeakSnowfieldComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElementTypes.h"

namespace
{
const FLinearColor PanelInk(0.016f, 0.018f, 0.021f, 0.94f);
const FLinearColor SecondaryText(0.71f, 0.73f, 0.74f);
const FLinearColor RecordLime(0.66f, 0.82f, 0.05f);
const FLinearColor SignalYellow(1.f, 0.78f, 0.05f);

UTextBlock* MakeLabel(UWidgetTree* Tree, int32 Size, FLinearColor Color = FLinearColor::White)
{
	auto* Label = Tree->ConstructWidget<UTextBlock>();
	Label->SetFontSize(Size);
	Label->SetColorAndOpacity(FSlateColor(Color));
	return Label;
}

void UpdateLabel(UTextBlock* Label, const FString& Value)
{
	if (Label->GetText().ToString() != Value) Label->SetText(FText::FromString(Value));
}

void SetLoadoutTexture(UImage* Icon, const FString& Asset, float Size)
{
	auto* Texture = Asset.IsEmpty() ? nullptr : LoadObject<UTexture2D>(nullptr, *Asset);
	Icon->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Icon->SetBrushFromTexture(Texture);
	if (Texture)
	{
		const FVector2D Pixels(Texture->GetSizeX(), Texture->GetSizeY());
		Icon->SetDesiredSizeOverride(Pixels * (Size / Pixels.GetMax()));
	}
}

UImage* MakeHudIcon(UWidgetTree* Tree, const FString& Asset, float Size)
{
	auto* Icon = Tree->ConstructWidget<UImage>();
	SetLoadoutTexture(Icon, Asset, Size);
	return Icon;
}
}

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
	Strip->SetBrushColor(PanelInk);
	Strip->SetPadding(FMargin(16, 10));
	UOverlaySlot* HudSlot = Root->AddChildToOverlay(Strip);
	HudSlot->SetHorizontalAlignment(HAlign_Left);
	HudSlot->SetVerticalAlignment(VAlign_Top);
	HudSlot->SetPadding(FMargin(18));
	UVerticalBox* Hud = WidgetTree->ConstructWidget<UVerticalBox>();
	Strip->SetContent(Hud);
	auto AddPair = [&](UVerticalBox* Parent, UWidget* Left, UTextBlock* Right)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Parent->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 0, 0, 2));
		auto* LeftSlot = Row->AddChildToHorizontalBox(Left);
		LeftSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LeftSlot->SetVerticalAlignment(VAlign_Center);
		Row->AddChildToHorizontalBox(Right)->SetVerticalAlignment(VAlign_Center);
	};
	WaveStatus = MakeLabel(WidgetTree, 14, SecondaryText);
	Clock = MakeLabel(WidgetTree, 22);
	AddPair(Hud, WaveStatus, Clock);
	auto* OperatorRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	Hud->AddChildToVerticalBox(OperatorRow)->SetPadding(FMargin(0, 3, 0, 4));
	auto* Portrait = MakeHudIcon(WidgetTree, ULeakItemConfig::Get().PortraitIcon, 56.f);
	OperatorRow->AddChildToHorizontalBox(Portrait)->SetVerticalAlignment(VAlign_Center);
	auto* Vitals = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* VitalsSlot = OperatorRow->AddChildToHorizontalBox(Vitals);
	VitalsSlot->SetPadding(FMargin(8, 0, 0, 0));
	VitalsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	auto* HealthLabel = MakeLabel(WidgetTree, 13, SecondaryText);
	HealthLabel->SetText(FText::FromString(TEXT("生命")));
	HealthValue = MakeLabel(WidgetTree, 13);
	AddPair(Vitals, HealthLabel, HealthValue);
	auto AddBar = [&](float Height, const FLinearColor& Color)
	{
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetMinDesiredWidth(180.f);
		Size->SetHeightOverride(Height);
		UVerticalBoxSlot* BarSlot = Vitals->AddChildToVerticalBox(Size);
		BarSlot->SetPadding(FMargin(0, 0, 0, 4));
		UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>();
		FProgressBarStyle Style = Bar->GetWidgetStyle();
		Style.SetBackgroundImage(FSlateColorBrush(FLinearColor(0.12f, 0.13f, 0.14f)));
		Style.SetFillImage(FSlateColorBrush(FLinearColor::White));
		Bar->SetWidgetStyle(Style);
		Bar->SetBorderPadding(FVector2D::ZeroVector);
		Bar->SetFillColorAndOpacity(Color);
		Size->SetContent(Bar);
		return Bar;
	};
	PlayerHealthBar = AddBar(9.f, FLinearColor(0.88f, 0.14f, 0.12f));
	auto* ExperienceLabel = WidgetTree->ConstructWidget<UHorizontalBox>();
	ExperienceLabel->AddChildToHorizontalBox(MakeHudIcon(WidgetTree, ULeakItemConfig::Get().RecordIcon, 22.f))->SetVerticalAlignment(VAlign_Center);
	LevelLabel = MakeLabel(WidgetTree, 13, RecordLime);
	ExperienceLabel->AddChildToHorizontalBox(LevelLabel)->SetPadding(FMargin(4, 0, 0, 0));
	ExperienceValue = MakeLabel(WidgetTree, 13);
	AddPair(Vitals, ExperienceLabel, ExperienceValue);
	PlayerExperienceBar = AddBar(6.f, RecordLime);
	auto* SkillRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	Hud->AddChildToVerticalBox(SkillRow)->SetPadding(FMargin(0, 3, 0, 0));
	SkillIcon = MakeHudIcon(WidgetTree, ULeakItemConfig::Get().Skill.Icon, 32.f);
	SkillRow->AddChildToHorizontalBox(SkillIcon)->SetVerticalAlignment(VAlign_Center);
	SkillStatus = MakeLabel(WidgetTree, 14);
	auto* SkillTextSlot = SkillRow->AddChildToHorizontalBox(SkillStatus);
	SkillTextSlot->SetVerticalAlignment(VAlign_Center);
	SkillTextSlot->SetPadding(FMargin(8, 0, 0, 0));
	InventoryPanel = WidgetTree->ConstructWidget<UBorder>();
	InventoryPanel->SetBrushColor(PanelInk);
	InventoryPanel->SetPadding(FMargin(12, 8));
	auto* InventorySlot = Root->AddChildToOverlay(InventoryPanel);
	InventorySlot->SetHorizontalAlignment(HAlign_Left);
	InventorySlot->SetVerticalAlignment(VAlign_Bottom);
	InventorySlot->SetPadding(FMargin(18));
	HudInventory = WidgetTree->ConstructWidget<UVerticalBox>();
	InventoryPanel->SetContent(HudInventory);

	Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrushColor(PanelInk);
	Panel->SetPadding(FMargin(26, 20));
	UOverlaySlot* Center = Root->AddChildToOverlay(Panel);
	Center->SetHorizontalAlignment(HAlign_Center);
	Center->SetVerticalAlignment(VAlign_Center);
	UVerticalBox* Menu = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* MenuSize = WidgetTree->ConstructWidget<USizeBox>();
	MenuSize->SetMinDesiredWidth(330.f);
	MenuSize->SetMaxDesiredWidth(450.f);
	MenuSize->SetContent(Menu);
	Panel->SetContent(MenuSize);
	Heading = WidgetTree->ConstructWidget<UTextBlock>();
	Heading->SetFontSize(22);
	Menu->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0, 0, 0, 12));
	ResultInventory = WidgetTree->ConstructWidget<UVerticalBox>();
	Menu->AddChildToVerticalBox(ResultInventory);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UButton* Button = WidgetTree->ConstructWidget<UButton>();
		FButtonStyle CardStyle = Button->GetStyle();
		CardStyle.SetNormal(FSlateColorBrush(FLinearColor(0.82f, 0.84f, 0.84f)));
		CardStyle.SetHovered(FSlateColorBrush(SignalYellow));
		CardStyle.SetPressed(FSlateColorBrush(FLinearColor(0.82f, 0.58f, 0.03f)));
		Button->SetStyle(CardStyle);
		UTextBlock* Caption = MakeLabel(WidgetTree, 17, FLinearColor(0.012f, 0.014f, 0.016f));
		Caption->SetAutoWrapText(true);
		auto* Detail = MakeLabel(WidgetTree, 14, FLinearColor(0.06f, 0.07f, 0.08f));
		Detail->SetAutoWrapText(true);
		auto* Copy = WidgetTree->ConstructWidget<UVerticalBox>();
		Copy->AddChildToVerticalBox(Caption);
		Copy->AddChildToVerticalBox(Detail)->SetPadding(FMargin(0, 3, 0, 0));
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		auto* Icon = WidgetTree->ConstructWidget<UImage>();
		auto* IconSlot = Row->AddChildToHorizontalBox(Icon);
		IconSlot->SetVerticalAlignment(VAlign_Center);
		IconSlot->SetPadding(FMargin(0, 0, 10, 0));
		auto* CopySlot = Row->AddChildToHorizontalBox(Copy);
		CopySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CopySlot->SetVerticalAlignment(VAlign_Center);
		auto* ContentSlot = CastChecked<UButtonSlot>(Button->AddChild(Row));
		ContentSlot->SetHorizontalAlignment(HAlign_Fill);
		ContentSlot->SetPadding(FMargin(12, 7));
		ChoiceIcons.Add(Icon);
		Menu->AddChildToVerticalBox(Button)->SetPadding(FMargin(0, 4));
		Buttons.Add(Button);
		Captions.Add(Caption);
		ChoiceDetails.Add(Detail);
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
	DeveloperPanel->SetBrushColor(PanelInk);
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

void ULeakArenaWidget::FillInventory(UVerticalBox* Box, const FLeakLoadout& Loadout)
{
	Box->ClearChildren();
	auto AddRow = [&](const TCHAR* Group, const TArray<FLeakHeldItem>& Items)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Box->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 3, 0, 0));
		auto* GroupLabel = MakeLabel(WidgetTree, 13, SecondaryText);
		GroupLabel->SetText(FText::FromString(FString::Printf(TEXT("%s %d/%d"), Group, Items.Num(), Loadout.Slots())));
		Row->AddChildToHorizontalBox(GroupLabel)->SetPadding(FMargin(0, 3, 10, 0));
		auto* ItemsBox = WidgetTree->ConstructWidget<UWrapBox>();
		ItemsBox->SetExplicitWrapSize(true);
		ItemsBox->SetWrapSize(Box == HudInventory ? 234.f : 272.f);
		ItemsBox->SetInnerSlotPadding(FVector2D(10, 3));
		Row->AddChildToHorizontalBox(ItemsBox);
		for (const FLeakHeldItem& Item : Items)
		{
			auto* ItemBox = WidgetTree->ConstructWidget<UHorizontalBox>();
			ItemsBox->AddChildToWrapBox(ItemBox);
			auto* Icon = WidgetTree->ConstructWidget<UImage>();
			SetLoadoutTexture(Icon, FLeakLoadout::IconAsset(Item.Id), 22.f);
			auto* IconSlot = ItemBox->AddChildToHorizontalBox(Icon);
			IconSlot->SetVerticalAlignment(VAlign_Center);
			auto* Label = MakeLabel(WidgetTree, 13);
			Label->SetText(FText::FromString(Item.Label));
			auto* LabelSlot = ItemBox->AddChildToHorizontalBox(Label);
			LabelSlot->SetVerticalAlignment(VAlign_Center);
			LabelSlot->SetPadding(FMargin(3, 0, 0, 0));
		}
	};
	AddRow(TEXT("装备"), Loadout.HeldEquipment());
	AddRow(TEXT("藏品"), Loadout.HeldRelics());
}

void ULeakArenaWidget::Refresh(const ALeakArenaMode& Mode, const ULeakCombatComponent& Combat)
{
#if !UE_BUILD_SHIPPING
	RefreshDeveloperPanel(Mode);
#endif
	const int32 Remaining = FMath::CeilToInt(Mode.Duration() - Mode.Time());
	const auto& SkillConfig = ULeakItemConfig::Get().Skill;
	const int32 Charge = FMath::Clamp(FMath::FloorToInt(SkillConfig.ChargeSeconds - (Combat.SkillReadyAt - Mode.Time())), 0, SkillConfig.ChargeSeconds);
	const FString Skill = Combat.IsCasting() ? TEXT("施放中") : Charge == SkillConfig.ChargeSeconds ? TEXT("就绪 · 空格施放") : FString::Printf(TEXT("%d/%d"), Charge, SkillConfig.ChargeSeconds);
	if (LastRewardRevision != Mode.RewardRevision)
	{
		FillInventory(HudInventory, Combat.Loadout);
	}
	const int32 ExperienceNeeded = Combat.ExperienceNeeded();
	const FString XP = Mode.SupplyExhausted() ? TEXT("升级已满") : FString::Printf(TEXT("%d/%d"), Combat.Experience, ExperienceNeeded);
	const FString Barrier = Combat.Loadout.Has(ELeakUpgrade::LivingArmor)
		? FString::Printf(TEXT("　屏障 %.0f/%.0f"), Combat.Barrier, ULeakItemConfig::Get().MaxBarrier) : FString();
	PlayerHealthBar->SetPercent(FMath::Clamp(Combat.Health / Combat.MaxHealth, 0.f, 1.f));
	PlayerExperienceBar->SetPercent(Mode.SupplyExhausted() ? 1.f : FMath::Clamp(float(Combat.Experience) / ExperienceNeeded, 0.f, 1.f));
	UpdateLabel(WaveStatus, FString::Printf(TEXT("%s　击杀 %d"), Mode.Wave().Name, Mode.KillCount()));
	UpdateLabel(Clock, FString::Printf(TEXT("%d:%02d"), Remaining / 60, Remaining % 60));
	UpdateLabel(HealthValue, FString::Printf(TEXT("%.0f / %.0f%s"), Combat.Health, Combat.MaxHealth, *Barrier));
	UpdateLabel(LevelLabel, FString::Printf(TEXT("等级 %d"), Combat.Level));
	UpdateLabel(ExperienceValue, Mode.SupplyExhausted() ? XP : FString::Printf(TEXT("经验 %s"), *XP));
	UpdateLabel(SkillStatus, FString::Printf(TEXT("%s　%s"), *SkillConfig.Name, *Skill));
	const bool bSkillAvailable = Combat.IsCasting() || Charge == SkillConfig.ChargeSeconds;
	SkillIcon->SetColorAndOpacity(bSkillAvailable ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f));
	SkillStatus->SetColorAndOpacity(FSlateColor(bSkillAvailable ? SignalYellow : SecondaryText));
	if (LastState == int32(Mode.State()) && LastRewardRevision == Mode.RewardRevision) return;
	LastState = int32(Mode.State());
	LastRewardRevision = Mode.RewardRevision;
	const bool bSelect = Mode.State() == ELeakRunState::SelectMode;
	const bool bResult = Mode.State() == ELeakRunState::Victory || Mode.State() == ELeakRunState::Defeat;
	InventoryPanel->SetVisibility(bSelect || bResult ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	ResultInventory->SetVisibility(bResult ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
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
		const FString Summary = FString::Printf(TEXT("%s\n生存 %.1f 秒　击杀 %d%s"),
			Mode.State() == ELeakRunState::Victory ? TEXT("作战完成") : TEXT("作战失败"), Mode.Time(), Mode.KillCount(), *Evolution);
		Heading->SetText(FText::FromString(Summary));
		FillInventory(ResultInventory, Combat.Loadout);
	}
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		const bool bVisible = bSelect ? Index < 2 : bSupply ? Mode.Choices().IsValidIndex(Index) : Index == 0;
		Buttons[Index]->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bVisible) continue;
		if (bSupply) SetLoadoutTexture(ChoiceIcons[Index], FLeakLoadout::IconAsset(Mode.Choices()[Index]), 44.f);
		else ChoiceIcons[Index]->SetVisibility(ESlateVisibility::Collapsed);
		FString Label = TEXT("重新开始");
		if (bSelect) Label = Index == 0 ? TEXT("8 分钟作战") : TEXT("90 秒切片");
		else if (bSupply) Label = Combat.Loadout.Describe(Mode.Choices()[Index]);
		FString Title, Detail;
		if (!Label.Split(TEXT("\n"), &Title, &Detail)) Title = Label;
		Captions[Index]->SetText(FText::FromString(Title.TrimEnd()));
		ChoiceDetails[Index]->SetText(FText::FromString(Detail));
		ChoiceDetails[Index]->SetVisibility(Detail.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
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
