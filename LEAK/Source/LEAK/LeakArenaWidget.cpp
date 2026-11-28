#include "LeakArenaWidget.h"

#include "LeakArenaMode.h"
#include "LeakHudConfig.h"
#include "Components/ScrollBox.h"
#include "LeakSnowfieldComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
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

void ULeakChoiceButton::Configure(ULeakArenaWidget* Widget, int32 Index)
{
	Arena = Widget;
	ChoiceIndex = Index;
	OnClicked.AddUniqueDynamic(this, &ULeakChoiceButton::Choose);
}

void ULeakChoiceButton::Choose()
{
	if (Arena) Arena->Select(ChoiceIndex);
}

void ULeakArenaWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	const auto& Config = ULeakHudConfig::Get();
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = Root;
	SkillReadyMarker.SetResourceObject(LoadObject<UTexture2D>(nullptr, *Config.SkillReadyMarkerIcon));
	Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	UBorder* Strip = WidgetTree->ConstructWidget<UBorder>();
	HudStrip = Strip;
	Strip->SetBrushColor(Config.PanelInk);
	Strip->SetPadding(Config.PanelPadding);
	UOverlaySlot* HudSlot = Root->AddChildToOverlay(Strip);
	HudSlot->SetHorizontalAlignment(HAlign_Left);
	HudSlot->SetVerticalAlignment(VAlign_Top);
	HudSlot->SetPadding(Config.ScreenMargin);
	UVerticalBox* Hud = WidgetTree->ConstructWidget<UVerticalBox>();
	Strip->SetContent(Hud);
	auto AddPair = [&](UVerticalBox* Parent, UWidget* Left, UTextBlock* Right)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Parent->AddChildToVerticalBox(Row)->SetPadding(Config.VitalsRowPadding);
		auto* LeftSlot = Row->AddChildToHorizontalBox(Left);
		LeftSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		LeftSlot->SetVerticalAlignment(VAlign_Center);
		Row->AddChildToHorizontalBox(Right)->SetVerticalAlignment(VAlign_Center);
	};
	WaveStatus = MakeLabel(WidgetTree, Config.StatusFont, Config.SecondaryText);
	Clock = MakeLabel(WidgetTree, Config.HeadingFont);
	AddPair(Hud, WaveStatus, Clock);
	auto* OperatorRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	Hud->AddChildToVerticalBox(OperatorRow)->SetPadding(Config.OperatorRowPadding);
	auto* Portrait = MakeHudIcon(WidgetTree, ULeakItemConfig::Get().PortraitIcon, Config.PortraitSize);
	OperatorRow->AddChildToHorizontalBox(Portrait)->SetVerticalAlignment(VAlign_Center);
	auto* Vitals = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* VitalsSlot = OperatorRow->AddChildToHorizontalBox(Vitals);
	VitalsSlot->SetPadding(Config.IconLabelPadding);
	VitalsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	auto* HealthLabel = MakeLabel(WidgetTree, Config.SmallFont, Config.SecondaryText);
	HealthLabel->SetText(FText::FromString(Config.HealthLabel));
	HealthValue = MakeLabel(WidgetTree, Config.SmallFont);
	AddPair(Vitals, HealthLabel, HealthValue);
	auto AddBar = [&](float Height, const FLinearColor& Color)
	{
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetMinDesiredWidth(Config.BarWidth);
		Size->SetHeightOverride(Height);
		UVerticalBoxSlot* BarSlot = Vitals->AddChildToVerticalBox(Size);
		BarSlot->SetPadding(Config.BarPadding);
		UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>();
		FProgressBarStyle Style = Bar->GetWidgetStyle();
		Style.SetBackgroundImage(FSlateColorBrush(Config.BarBackground));
		Style.SetFillImage(FSlateColorBrush(FLinearColor::White));
		Bar->SetWidgetStyle(Style);
		Bar->SetBorderPadding(FVector2D::ZeroVector);
		Bar->SetFillColorAndOpacity(Color);
		Size->SetContent(Bar);
		return Bar;
	};
	PlayerHealthBar = AddBar(Config.HealthBarHeight, Config.HealthFill);
	auto* ExperienceLabel = WidgetTree->ConstructWidget<UHorizontalBox>();
	ExperienceLabel->AddChildToHorizontalBox(MakeHudIcon(WidgetTree, ULeakItemConfig::Get().RecordIcon, Config.InventoryIconSize))->SetVerticalAlignment(VAlign_Center);
	LevelLabel = MakeLabel(WidgetTree, Config.SmallFont, Config.RecordLime);
	ExperienceLabel->AddChildToHorizontalBox(LevelLabel)->SetPadding(Config.LevelPadding);
	ExperienceValue = MakeLabel(WidgetTree, Config.SmallFont);
	AddPair(Vitals, ExperienceLabel, ExperienceValue);
	PlayerExperienceBar = AddBar(Config.ExperienceBarHeight, Config.RecordLime);
	auto* SkillRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	Hud->AddChildToVerticalBox(SkillRow)->SetPadding(Config.RowPadding);
	SkillIcon = MakeHudIcon(WidgetTree, ULeakItemConfig::Get().Skill.Icon, Config.SkillIconSize);
	SkillRow->AddChildToHorizontalBox(SkillIcon)->SetVerticalAlignment(VAlign_Center);
	SkillStatus = MakeLabel(WidgetTree, Config.StatusFont);
	auto* SkillTextSlot = SkillRow->AddChildToHorizontalBox(SkillStatus);
	SkillTextSlot->SetVerticalAlignment(VAlign_Center);
	SkillTextSlot->SetPadding(Config.IconLabelPadding);
	InventoryPanel = WidgetTree->ConstructWidget<UBorder>();
	InventoryPanel->SetBrushColor(Config.PanelInk);
	InventoryPanel->SetPadding(Config.InventoryPadding);
	auto* InventorySlot = Root->AddChildToOverlay(InventoryPanel);
	InventorySlot->SetHorizontalAlignment(HAlign_Left);
	InventorySlot->SetVerticalAlignment(VAlign_Bottom);
	InventorySlot->SetPadding(Config.ScreenMargin);
	HudInventory = WidgetTree->ConstructWidget<UVerticalBox>();
	InventoryPanel->SetContent(HudInventory);

	Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrushColor(Config.PanelInk);
	Panel->SetPadding(Config.MenuPadding);
	UOverlaySlot* Center = Root->AddChildToOverlay(Panel);
	Center->SetHorizontalAlignment(HAlign_Center);
	Center->SetVerticalAlignment(VAlign_Center);
	UVerticalBox* Menu = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* MenuSize = WidgetTree->ConstructWidget<USizeBox>();
	MenuSize->SetMinDesiredWidth(Config.MenuMinWidth);
	MenuSize->SetMaxDesiredWidth(Config.MenuMaxWidth);
	MenuSize->SetMaxDesiredHeight(Config.MenuMaxHeight);
	auto* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	Scroll->AddChild(Menu);
	MenuSize->SetContent(Scroll);
	Panel->SetContent(MenuSize);
	Heading = WidgetTree->ConstructWidget<UTextBlock>();
	Heading->SetFontSize(Config.HeadingFont);
	Menu->AddChildToVerticalBox(Heading)->SetPadding(Config.HeadingPadding);
	ResultInventory = WidgetTree->ConstructWidget<UVerticalBox>();
	Menu->AddChildToVerticalBox(ResultInventory);
	for (int32 Index = 0; Index < FMath::Max(2, ULeakItemConfig::Get().OfferLimit()); ++Index)
	{
		auto* Button = WidgetTree->ConstructWidget<ULeakChoiceButton>();
		Button->Configure(this, Index);
		FButtonStyle CardStyle = Button->GetStyle();
		CardStyle.SetNormal(FSlateColorBrush(Config.CardNormal));
		CardStyle.SetHovered(FSlateColorBrush(Config.SignalYellow));
		CardStyle.SetPressed(FSlateColorBrush(Config.CardPressed));
		Button->SetStyle(CardStyle);
		UTextBlock* Caption = MakeLabel(WidgetTree, Config.CardFont, Config.CardText);
		Caption->SetAutoWrapText(true);
		auto* Detail = MakeLabel(WidgetTree, Config.StatusFont, Config.CardDetail);
		Detail->SetAutoWrapText(true);
		auto* Copy = WidgetTree->ConstructWidget<UVerticalBox>();
		Copy->AddChildToVerticalBox(Caption);
		Copy->AddChildToVerticalBox(Detail)->SetPadding(Config.RowPadding);
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		auto* Icon = WidgetTree->ConstructWidget<UImage>();
		auto* IconSlot = Row->AddChildToHorizontalBox(Icon);
		IconSlot->SetVerticalAlignment(VAlign_Center);
		IconSlot->SetPadding(Config.CardIconPadding);
		auto* CopySlot = Row->AddChildToHorizontalBox(Copy);
		CopySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CopySlot->SetVerticalAlignment(VAlign_Center);
		auto* ContentSlot = CastChecked<UButtonSlot>(Button->AddChild(Row));
		ContentSlot->SetHorizontalAlignment(HAlign_Fill);
		ContentSlot->SetPadding(Config.CardContentPadding);
		ChoiceIcons.Add(Icon);
		Menu->AddChildToVerticalBox(Button)->SetPadding(Config.CardPadding);
		Buttons.Add(Button);
		Captions.Add(Caption);
		ChoiceDetails.Add(Detail);
	}
	Panel->SetVisibility(ESlateVisibility::Collapsed);
#if !UE_BUILD_SHIPPING
	BuildDeveloperPanel(Root);
#endif
}

#if !UE_BUILD_SHIPPING
void ULeakArenaWidget::BuildDeveloperPanel(UOverlay* Root)
{
	const auto& Config = ULeakHudConfig::Get();
	DeveloperPanel = WidgetTree->ConstructWidget<UBorder>();
	DeveloperPanel->SetPadding(Config.PanelPadding);
	DeveloperPanel->SetBrushColor(Config.PanelInk);
	UOverlaySlot* DeveloperSlot = Root->AddChildToOverlay(DeveloperPanel);
	DeveloperSlot->SetHorizontalAlignment(HAlign_Right);
	DeveloperSlot->SetVerticalAlignment(VAlign_Top);
	DeveloperSlot->SetPadding(Config.ScreenMargin);

	UVerticalBox* Menu = WidgetTree->ConstructWidget<UVerticalBox>();
	DeveloperPanel->SetContent(Menu);
	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>();
	Title->SetFontSize(Config.DeveloperFont);
	Title->SetText(FText::FromString(Config.DeveloperTitle));
	Menu->AddChildToVerticalBox(Title);
	SpawnControls = WidgetTree->ConstructWidget<UVerticalBox>();
	Menu->AddChildToVerticalBox(SpawnControls);
	SpawnControls->SetVisibility(ESlateVisibility::Collapsed);
	UButton* MapButton = WidgetTree->ConstructWidget<UButton>();
	MapButtonLabel = WidgetTree->ConstructWidget<UTextBlock>();
	MapButtonLabel->SetFontSize(Config.DeveloperFont);
	MapButtonLabel->SetColorAndOpacity(FSlateColor(Config.DeveloperText));
	if (const auto* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>())
		MapButtonLabel->SetText(FText::FromString(FString::Format(*Config.SwitchMap, FStringFormatNamedArguments{{TEXT("map"), Mode->GetSnowfield()->NextMapName()}})));
	MapButton->SetContent(MapButtonLabel);
	MapButton->OnClicked.AddDynamic(this, &ULeakArenaWidget::SwitchMap);
	SpawnControls->AddChildToVerticalBox(MapButton)->SetPadding(Config.MapButtonPadding);
	EnemyCount = WidgetTree->ConstructWidget<UTextBlock>();
	EnemyCount->SetFontSize(Config.StatusFont);
	SpawnControls->AddChildToVerticalBox(EnemyCount)->SetPadding(Config.EnemyCountPadding);
	for (const int32 Count : Config.SpawnCounts)
	{
		ULeakSpawnButton* Button = WidgetTree->ConstructWidget<ULeakSpawnButton>();
		Button->Configure(Count);
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetFontSize(Config.DeveloperFont);
		Label->SetColorAndOpacity(FSlateColor(Config.DeveloperText));
		Label->SetText(FText::FromString(FString::Format(*Config.SpawnButton, FStringFormatNamedArguments{{TEXT("count"), Count}, {TEXT("enemy"), ULeakArenaConfig::Get().Slug.Name}})));
		Button->SetContent(Label);
		SpawnControls->AddChildToVerticalBox(Button)->SetPadding(Config.SpawnButtonPadding);
	}
}

void ULeakArenaWidget::RefreshDeveloperPanel(const ALeakArenaMode& Mode)
{
	const auto& Config = ULeakHudConfig::Get();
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
	EnemyCount->SetText(FText::FromString(FString::Format(*Config.EnemyCount, FStringFormatNamedArguments{{TEXT("living"), Living}, {TEXT("pending"), Pending}})));
}
#endif

void ULeakArenaWidget::SwitchMap()
{
#if !UE_BUILD_SHIPPING
	const auto& Config = ULeakHudConfig::Get();
	auto* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>();
	if (!Mode || !Mode->IsDeveloperPanelOpen() || Mode->State() != ELeakRunState::Combat) return;
	if (Mode->SwitchDeveloperMap())
		MapButtonLabel->SetText(FText::FromString(FString::Format(*Config.SwitchMap, FStringFormatNamedArguments{{TEXT("map"), Mode->GetSnowfield()->NextMapName()}})));
	else
		MapButtonLabel->SetText(FText::FromString(Config.MapUnavailable));
	UWidgetBlueprintLibrary::SetFocusToGameViewport();
#endif
}

void ULeakArenaWidget::FillInventory(UVerticalBox* Box, const FLeakLoadout& Loadout)
{
	const auto& Config = ULeakHudConfig::Get();
	Box->ClearChildren();
	auto AddRow = [&](const FString& Group, const TArray<FLeakHeldItem>& Items)
	{
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Box->AddChildToVerticalBox(Row)->SetPadding(Config.RowPadding);
		auto* GroupLabel = MakeLabel(WidgetTree, Config.SmallFont, Config.SecondaryText);
		GroupLabel->SetText(FText::FromString(FString::Format(*Config.InventoryCount, FStringFormatNamedArguments{
			{TEXT("group"), Group}, {TEXT("count"), Items.Num()}, {TEXT("slots"), Loadout.Slots()}})));
		Row->AddChildToHorizontalBox(GroupLabel)->SetPadding(Config.GroupPadding);
		auto* ItemsBox = WidgetTree->ConstructWidget<UWrapBox>();
		ItemsBox->SetExplicitWrapSize(true);
		ItemsBox->SetWrapSize(Box == HudInventory ? Config.InventoryWrapWidth : Config.ResultWrapWidth);
		ItemsBox->SetInnerSlotPadding(Config.ItemSpacing);
		Row->AddChildToHorizontalBox(ItemsBox);
		for (const FLeakHeldItem& Item : Items)
		{
			auto* ItemBox = WidgetTree->ConstructWidget<UHorizontalBox>();
			ItemsBox->AddChildToWrapBox(ItemBox);
			auto* Icon = WidgetTree->ConstructWidget<UImage>();
			SetLoadoutTexture(Icon, FLeakLoadout::IconAsset(Item.Id), Config.InventoryIconSize);
			auto* IconSlot = ItemBox->AddChildToHorizontalBox(Icon);
			IconSlot->SetVerticalAlignment(VAlign_Center);
			auto* Label = MakeLabel(WidgetTree, Config.SmallFont);
			Label->SetText(FText::FromString(Item.Label));
			auto* LabelSlot = ItemBox->AddChildToHorizontalBox(Label);
			LabelSlot->SetVerticalAlignment(VAlign_Center);
			LabelSlot->SetPadding(Config.ItemLabelPadding);
		}
	};
	AddRow(Config.EquipmentLabel, Loadout.HeldEquipment());
	AddRow(Config.RelicsLabel, Loadout.HeldRelics());
}

void ULeakArenaWidget::Refresh(const ALeakArenaMode& Mode, const ULeakCombatComponent& Combat)
{
	const auto& Config = ULeakHudConfig::Get();
#if !UE_BUILD_SHIPPING
	RefreshDeveloperPanel(Mode);
#endif
	const int32 Remaining = FMath::CeilToInt(Mode.Duration() - Mode.Time());
	const auto& SkillConfig = ULeakItemConfig::Get().Skill;
	const int32 Charge = FMath::Clamp(FMath::FloorToInt(SkillConfig.ChargeSeconds - (Combat.SkillReadyAt - Mode.Time()) * Combat.SkillChargeRate()), 0, SkillConfig.ChargeSeconds);
	const bool bReady = Combat.IsSkillReady(Mode.Time());
	const FString Skill = Combat.IsCasting() ? Config.Casting : bReady ? Config.SkillReady : FString::Printf(TEXT("%d/%d"), Charge, SkillConfig.ChargeSeconds);
	if (LastRewardRevision != Mode.RewardRevision)
	{
		FillInventory(HudInventory, Combat.Loadout);
	}
	const int32 ExperienceNeeded = Combat.ExperienceNeeded();
	const FString XP = Mode.SupplyExhausted() ? Config.MaxLevel : FString::Printf(TEXT("%d/%d"), Combat.Experience, ExperienceNeeded);
	const FString Barrier = Combat.Loadout.HasEffect(ELeakItemEffect::Barrier)
		? TEXT("　") + FString::Format(*Config.BarrierValue, FStringFormatNamedArguments{{TEXT("current"), FMath::RoundToInt(Combat.Barrier)}, {TEXT("max"), FMath::RoundToInt(ULeakItemConfig::Get().MaxBarrier)}}) : FString();
	PlayerHealthBar->SetPercent(FMath::Clamp(Combat.Health / Combat.MaxHealth, 0.f, 1.f));
	PlayerExperienceBar->SetPercent(Mode.SupplyExhausted() ? 1.f : FMath::Clamp(float(Combat.Experience) / ExperienceNeeded, 0.f, 1.f));
	UpdateLabel(WaveStatus, FString::Format(*Config.WaveStatus, FStringFormatNamedArguments{{TEXT("wave"), Mode.Wave().Name}, {TEXT("kills"), Mode.KillCount()}}));
	UpdateLabel(Clock, FString::Printf(TEXT("%d:%02d"), Remaining / 60, Remaining % 60));
	UpdateLabel(HealthValue, FString::Printf(TEXT("%.0f / %.0f%s"), Combat.Health, Combat.MaxHealth, *Barrier));
	UpdateLabel(LevelLabel, FString::Format(*Config.LevelLabel, FStringFormatNamedArguments{{TEXT("level"), Combat.Level}}));
	UpdateLabel(ExperienceValue, Mode.SupplyExhausted() ? XP : FString::Format(*Config.ExperienceLabel, FStringFormatNamedArguments{{TEXT("xp"), XP}}));
	UpdateLabel(SkillStatus, FString::Format(*Config.SkillStatus, FStringFormatNamedArguments{{TEXT("skill"), SkillConfig.Name}, {TEXT("status"), Skill}}));
	const bool bSkillAvailable = Combat.IsCasting() || bReady;
	SkillIcon->SetColorAndOpacity(bSkillAvailable ? FLinearColor::White : Config.CoolingIcon);
	SkillStatus->SetColorAndOpacity(FSlateColor(bSkillAvailable ? Config.SignalYellow : Config.SecondaryText));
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
		Heading->SetText(FText::FromString(FString::Format(*Config.SelectHeading, FStringFormatNamedArguments{{TEXT("map"), Mode.GetSnowfield()->MapName()}})));
	else if (Mode.State() == ELeakRunState::Chest)
		Heading->SetText(FText::FromString(Config.ChestHeading));
	else if (bSupply)
		Heading->SetText(FText::FromString(Config.SupplyHeading));
	else
	{
		FString Summary = Mode.State() == ELeakRunState::Victory ? Config.Victory : Config.Defeat;
		Summary += TEXT("\n") + FString::Format(*Config.ResultStats, FStringFormatNamedArguments{{TEXT("seconds"), FString::Printf(TEXT("%.1f"), Mode.Time())}, {TEXT("kills"), Mode.KillCount()}});
		if (Mode.FirstEvolution >= 0.)
		{
			const int32 Seconds = int32(Mode.FirstEvolution);
			const FString Time = FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60);
			Summary += TEXT("\n") + FString::Format(*Config.FirstEvolution, FStringFormatNamedArguments{{TEXT("time"), Time}});
		}
		Heading->SetText(FText::FromString(Summary));
		FillInventory(ResultInventory, Combat.Loadout);
	}
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		const bool bVisible = bSelect ? Index < 2 : bSupply ? Mode.Choices().IsValidIndex(Index) : Index == 0;
		Buttons[Index]->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bVisible) continue;
		if (bSupply) SetLoadoutTexture(ChoiceIcons[Index], FLeakLoadout::IconAsset(Mode.Choices()[Index]), Config.CardIconSize);
		else ChoiceIcons[Index]->SetVisibility(ESlateVisibility::Collapsed);
		FString Label = Config.Restart;
		if (bSelect) Label = LeakRunRules(Index == 0).DisplayName;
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

int32 ULeakArenaWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	Layer = Super::NativePaint(Args, Geometry, Cull, Elements, Layer, Style, bEnabled);
	const auto& Config = ULeakHudConfig::Get();
	const APlayerController* PC = GetOwningPlayer();
	const ALeakArenaMode* Mode = PC ? PC->GetWorld()->GetAuthGameMode<ALeakArenaMode>() : nullptr;
	if (!Mode || Mode->State() != ELeakRunState::Combat) return Layer;
	const ALeakArenaPawn* Pawn = Cast<ALeakArenaPawn>(PC->GetPawn());
	FVector2D Anchor;
	if (Pawn && Pawn->Combat->IsSkillReady(Mode->Time()) && SkillReadyMarker.GetResourceObject()
		&& UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Pawn->SkillMarkerLocation(), Anchor, false))
	{
		const FVector2f Size(Config.SkillIconSize, Config.SkillIconSize);
		const FVector2f TopLeft = FVector2f(Anchor) - FVector2f(Size.X * 0.5f, Size.Y);
		FSlateDrawElement::MakeBox(Elements, ++Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)), &SkillReadyMarker);
	}
	if (!Mode->Rules().bEliteChests) return Layer;
	const FVector2f Half = FVector2f(Geometry.GetLocalSize()) * 0.5f;
	const FVector2f Bounds = Half - FVector2f(Config.MarkerMargin, Config.MarkerMargin);
	if (Bounds.X <= 0.f || Bounds.Y <= 0.f) return Layer;
	++Layer;
	auto Draw = [&](TArray<FVector2f> Points, FLinearColor Color)
	{
		FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Color, true, Config.MarkerLineWidth);
	};
	const FVector2f Directions[] = {{0,-1}, {1,0}, {0,1}, {-1,0}};
	auto Arrow = [&](FVector2f Tip, FVector2f Dir, FLinearColor Color)
	{
		const FVector2f Base = Tip - Dir * Config.ArrowLength;
		const FVector2f Side(-Dir.Y * Config.ArrowHalfWidth, Dir.X * Config.ArrowHalfWidth);
		Draw({Base - Side, Tip, Base + Side}, Color);
	};
	for (int32 Edge : Mode->EntryEdges())
	{
		const FVector2f Dir = Directions[Edge];
		Arrow(Half + Dir * Bounds - Dir * Config.EntryArrowInset, -Dir, Config.EntryArrow);
	}
	int32 Width, Height;
	PC->GetViewportSize(Width, Height);
	if (Width <= 0 || Height <= 0) return Layer;
	const FLinearColor Gold = Config.ChestMarker;
	for (const FVector& Chest : Mode->ChestLocations())
	{
		FVector2D Screen;
		if (!PC->ProjectWorldLocationToScreen(Chest, Screen)) continue;
		const FVector2f Delta(float(Screen.X / Width * 2. - 1.) * Half.X, float(Screen.Y / Height * 2. - 1.) * Half.Y);
		const float Ratio = FMath::Max(FMath::Abs(Delta.X) / Bounds.X, FMath::Abs(Delta.Y) / Bounds.Y);
		if (Ratio > 1.f) Arrow(Half + Delta / Ratio, Delta.GetSafeNormal(), Gold);
		else
		{
			const FVector2f P = Half + Delta, X(Config.ChestMarkerRadius, 0.f), Y(0.f, Config.ChestMarkerRadius);
			Draw({P-X, P-Y, P+X, P+Y, P-X}, Gold);
		}
	}
	return Layer;
}
