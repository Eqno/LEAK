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
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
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

UWidget* MakeInventoryIcon(UWidgetTree* Tree, const FLeakHeldItem& Item, float Size)
{
	auto* Icon = MakeHudIcon(Tree, FLeakLoadout::IconAsset(Item.Id), Size);
	const auto& Items = ULeakItemConfig::Get();
	if (Item.BaseId == Item.Id || !Items.Item(Item.Id).Icon.IsEmpty()) return Icon;
	const auto* Recipe = Items.Recipes.FindByPredicate([&](const FLeakRecipe& Entry) { return Entry.Upgrade == Item.Id; });
	if (!Recipe || Recipe->RelicRank <= 0) return Icon;

	auto* Composite = Tree->ConstructWidget<UOverlay>();
	auto* Base = Composite->AddChildToOverlay(Icon);
	Base->SetHorizontalAlignment(HAlign_Center);
	Base->SetVerticalAlignment(VAlign_Center);
	auto* Corner = Composite->AddChildToOverlay(MakeHudIcon(Tree, FLeakLoadout::IconAsset(Recipe->Relic), Size * 0.5f));
	Corner->SetHorizontalAlignment(HAlign_Right);
	Corner->SetVerticalAlignment(VAlign_Bottom);
	return Composite;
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

void ULeakChoiceButton::Configure(FSimpleDelegate InAction)
{
	Action = MoveTemp(InAction);
	OnClicked.AddUniqueDynamic(this, &ULeakChoiceButton::Choose);
}

void ULeakChoiceButton::Choose()
{
	Action.ExecuteIfBound();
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
	Portrait = MakeHudIcon(WidgetTree, ULeakItemConfig::Get().PortraitIcon, Config.PortraitSize);
	OperatorRow->AddChildToHorizontalBox(Portrait)->SetVerticalAlignment(VAlign_Center);
	auto* Vitals = WidgetTree->ConstructWidget<UVerticalBox>();
	auto* VitalsSlot = OperatorRow->AddChildToHorizontalBox(Vitals);
	VitalsSlot->SetPadding(Config.IconLabelPadding);
	VitalsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	VitalsSlot->SetVerticalAlignment(VAlign_Center);
	auto AddBar = [&](float Height, const FLinearColor& Color)
	{
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
		Size->SetMinDesiredWidth(Config.BarWidth);
		Size->SetHeightOverride(Height);
		Vitals->AddChildToVerticalBox(Size);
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
	PlayerExperienceBar = AddBar(Config.ExperienceBarHeight, Config.RecordLime);
	BarrierLabel = MakeLabel(WidgetTree, Config.SmallFont, Config.SecondaryText);
	Vitals->AddChildToVerticalBox(BarrierLabel)->SetHorizontalAlignment(HAlign_Right);
	auto* SkillRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	Hud->AddChildToVerticalBox(SkillRow)->SetPadding(Config.RowPadding);
	SkillIcon = MakeHudIcon(WidgetTree, ULeakItemConfig::Get().Skill.Icon, Config.SkillIconSize);
	SkillRow->AddChildToHorizontalBox(SkillIcon)->SetVerticalAlignment(VAlign_Center);
	SkillStatus = MakeLabel(WidgetTree, Config.StatusFont);
	auto* SkillTextSlot = SkillRow->AddChildToHorizontalBox(SkillStatus);
	SkillTextSlot->SetVerticalAlignment(VAlign_Center);
	SkillTextSlot->SetPadding(Config.IconLabelPadding);
	auto* HudInventory = WidgetTree->ConstructWidget<UVerticalBox>();
	Hud->AddChildToVerticalBox(HudInventory)->SetPadding(Config.InventoryPadding);
	auto AddInventoryRow = [&]()
	{
		auto* RowSize = WidgetTree->ConstructWidget<USizeBox>();
		RowSize->SetMinDesiredHeight(Config.InventoryIconSize + 2.f * Config.InventoryIconInset);
		HudInventory->AddChildToVerticalBox(RowSize)->SetPadding(Config.RowPadding);
		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		RowSize->SetContent(Row);
		return Row;
	};
	EquipmentRow = AddInventoryRow();
	RelicRow = AddInventoryRow();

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
	for (int32 Index = 0; Index < FMath::Max(2, ULeakItemConfig::Get().OfferLimit()); ++Index)
	{
		auto* Button = WidgetTree->ConstructWidget<ULeakChoiceButton>();
		Button->Configure(FSimpleDelegate::CreateUObject(this, &ULeakArenaWidget::Select, Index));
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
		auto* Recipes = WidgetTree->ConstructWidget<UVerticalBox>();
		Copy->AddChildToVerticalBox(Recipes);
		ChoiceRecipes.Add(Recipes);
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
		Label->SetText(FText::FromString(FString::Format(*Config.SpawnButton, FStringFormatNamedArguments{{TEXT("count"), Count}, {TEXT("enemy"), ULeakArenaConfig::Get().Enemy(ULeakArenaConfig::Get().DefaultEnemy).Name}})));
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

void ULeakArenaWidget::RefreshInventory(const FLeakLoadout& Loadout, bool bAnimate)
{
	const auto& Config = ULeakHudConfig::Get();
	const float FrameSize = Config.InventoryIconSize + 2.f * Config.InventoryIconInset;
	const FSlateRoundedBoxBrush FrameBrush(Config.BarBackground, 0.f, Config.SecondaryText, 1.f);
	auto UpdateRow = [&](UHorizontalBox* Row, const TArray<FLeakHeldItem>& Items)
	{
		for (const FLeakHeldItem& Item : Items)
		{
			auto& Tile = InventoryTiles.FindOrAdd(Item.BaseId);
			const int32 Rank = Loadout.Rank(Item.BaseId);
			const bool bNew = !Tile.Frame.IsValid();
			if (!bNew && Tile.DisplayId == Item.Id && Tile.Rank == Rank) continue;
			if (bNew)
			{
				auto* Size = WidgetTree->ConstructWidget<USizeBox>();
				Size->SetWidthOverride(FrameSize);
				Size->SetHeightOverride(FrameSize);
				auto* Frame = WidgetTree->ConstructWidget<UBorder>();
				Frame->SetBrush(FrameBrush);
				Frame->SetPadding(FMargin(Config.InventoryIconInset));
				Frame->SetHorizontalAlignment(HAlign_Center);
				Frame->SetVerticalAlignment(VAlign_Center);
				Size->SetContent(Frame);
				const float Gap = Row->GetChildrenCount() > 0 ? Config.InventoryIconSpacing : 0.f;
				Row->AddChildToHorizontalBox(Size)->SetPadding(FMargin(Gap, 0.f, 0.f, 0.f));
				Tile.Frame = Frame;
			}
			if (bNew || Tile.DisplayId != Item.Id)
				Tile.Frame->SetContent(MakeInventoryIcon(WidgetTree, Item, Config.InventoryIconSize));
			Tile.DisplayId = Item.Id;
			Tile.Rank = Rank;
			Tile.bFadeIcon = bNew;
			Tile.FeedbackStart = bAnimate ? FPlatformTime::Seconds() : -1.;
		}
	};
	UpdateRow(EquipmentRow, Loadout.HeldEquipment());
	UpdateRow(RelicRow, Loadout.HeldRelics());
}

void ULeakArenaWidget::UpdateInventoryFeedback()
{
	const auto& Config = ULeakHudConfig::Get();
	const double Now = FPlatformTime::Seconds();
	for (auto& Pair : InventoryTiles)
	{
		auto& Tile = Pair.Value;
		if (Tile.FeedbackStart < 0.) continue;
		const float Duration = Tile.bFadeIcon ? Config.InventoryFadeSeconds : Config.InventoryHighlightSeconds;
		const float Alpha = Duration > 0.f ? FMath::Clamp(float((Now - Tile.FeedbackStart) / Duration), 0.f, 1.f) : 1.f;
		Tile.Frame->GetContent()->SetRenderOpacity(Tile.bFadeIcon ? Alpha : 1.f);
		if (!Tile.bFadeIcon)
		{
			const auto Color = FMath::Lerp(Config.SignalYellow, Config.SecondaryText, Alpha);
			Tile.Frame->SetBrush(FSlateRoundedBoxBrush(Config.BarBackground, 0.f, Color, 2.f - Alpha));
		}
		if (Alpha >= 1.f) Tile.FeedbackStart = -1.;
	}
}

void ULeakArenaWidget::FillCardRecipes(UVerticalBox* Box, const FLeakLoadout& Loadout, FName Choice)
{
	const auto& Items = ULeakItemConfig::Get();
	const auto& Hud = ULeakHudConfig::Get();
	for (const FLeakRecipe& Recipe : Items.Recipes)
	{
		const bool bEvolutionCard = Choice == Recipe.Upgrade;
		const bool bMaterialCard = Choice == Recipe.Device || (Recipe.RelicRank > 0 && Choice == Recipe.Relic);
		if ((!bMaterialCard && !bEvolutionCard) || Loadout.Has(Recipe.Upgrade)) continue;
		const int32 DeviceRank = Items.RequiredDeviceRank(Recipe);
		if (DeviceRank == INDEX_NONE) continue;

		auto* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Box->AddChildToVerticalBox(Row)->SetPadding(Hud.RowPadding);
		TArray<FString> Missing;
		auto AddIngredient = [&](FName Id, int32 RequiredRank)
		{
			const int32 AfterPick = Loadout.Rank(Id) + (Choice == Id ? 1 : 0);
			auto* Icon = MakeHudIcon(WidgetTree, FLeakLoadout::IconAsset(Id), Hud.InventoryIconSize);
			auto* Slot = Row->AddChildToHorizontalBox(Icon);
			Slot->SetVerticalAlignment(VAlign_Center);
			Slot->SetPadding(FMargin(0.f, 0.f, Hud.InventoryIconSpacing, 0.f));
			if (AfterPick >= RequiredRank) return;
			Icon->SetColorAndOpacity(Hud.CoolingIcon);
			const auto& Format = AfterPick == 0 ? Hud.RecipeMissingItem : Hud.RecipeMissingRanks;
			Missing.Add(FString::Format(*Format, FStringFormatNamedArguments{
				{TEXT("name"), Items.Item(Id).Name}, {TEXT("rank"), RequiredRank}, {TEXT("count"), RequiredRank - AfterPick}}));
		};
		AddIngredient(Recipe.Device, DeviceRank);
		if (Recipe.RelicRank > 0) AddIngredient(Recipe.Relic, Recipe.RelicRank);

		auto* Target = MakeLabel(WidgetTree, Hud.SmallFont, Hud.CardText);
		Target->SetAutoWrapText(true);
		Target->SetText(FText::FromString(bEvolutionCard ? Hud.RecipeComplete : FString::Format(*Hud.RecipeTarget,
			FStringFormatNamedArguments{{TEXT("name"), Items.Item(Recipe.Upgrade).Name}})));
		auto* TargetSlot = Row->AddChildToHorizontalBox(Target);
		TargetSlot->SetVerticalAlignment(VAlign_Center);
		TargetSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		if (bEvolutionCard) continue;

		auto* Progress = MakeLabel(WidgetTree, Hud.SmallFont, Hud.CardDetail);
		Progress->SetAutoWrapText(true);
		Progress->SetText(FText::FromString(Missing.IsEmpty() ? Hud.RecipeReadyAfterPick : FString::Format(*Hud.RecipeRemaining,
			FStringFormatNamedArguments{{TEXT("missing"), FString::Join(Missing, TEXT(" · "))}})));
		Box->AddChildToVerticalBox(Progress);
	}
}

void ULeakArenaWidget::Refresh(const ALeakArenaMode& Mode, const ULeakCombatComponent& Combat)
{
	const auto& Config = ULeakHudConfig::Get();
#if !UE_BUILD_SHIPPING
	RefreshDeveloperPanel(Mode);
#endif
	if (Mode.State() == ELeakRunState::SelectMode)
	{
		if (!MainMenu)
		{
			HudStrip->SetVisibility(ESlateVisibility::Collapsed);
			Panel->SetVisibility(ESlateVisibility::Collapsed);
			BuildMainMenu(Mode.GetSnowfield()->CurrentMapIndex(), ETerminalPage::Operators);
		}
		LastState = int32(ELeakRunState::SelectMode);
		return;
	}
	if (MainMenu)
	{
		MainMenu->RemoveFromParent();
		MainMenu = nullptr;
	}
	const int32 Remaining = FMath::CeilToInt(Mode.Duration() - Mode.Time());
	const auto& SkillConfig = Combat.Skill();
	if (Combat.Operator && DisplayedOperator != Combat.Operator->Id)
	{
		DisplayedOperator = Combat.Operator->Id;
		SetLoadoutTexture(Portrait, Combat.Operator->Portrait(), Config.PortraitSize);
		SetLoadoutTexture(SkillIcon, SkillConfig.Icon, Config.SkillIconSize);
	}
	const int32 Charge = FMath::Clamp(FMath::FloorToInt(SkillConfig.ChargeSeconds - (Combat.SkillReadyAt - Mode.Time()) * Combat.SkillChargeRate()), 0, SkillConfig.ChargeSeconds);
	const bool bReady = Combat.IsSkillReady(Mode.Time());
	const FString Skill = Combat.IsCasting() ? Config.Casting : bReady ? FString::Format(*Config.SkillReady, FStringFormatNamedArguments{{TEXT("key"), ULeakArenaConfig::Get().CastKey.GetDisplayName().ToString()}}) : FString::Printf(TEXT("%d/%d"), Charge, SkillConfig.ChargeSeconds);
	if (LastRewardRevision != Mode.RewardRevision)
	{
		const bool bAnimate = LastState != INDEX_NONE && LastState != int32(ELeakRunState::SelectMode);
		RefreshInventory(Combat.Loadout, bAnimate);
	}
	UpdateInventoryFeedback();
	const int32 ExperienceNeeded = Combat.ExperienceNeeded();
	const FString Barrier = Combat.Loadout.HasEffect(ELeakItemEffect::Barrier)
		? FString::Format(*Config.BarrierValue, FStringFormatNamedArguments{{TEXT("current"), FMath::RoundToInt(Combat.Barrier)}, {TEXT("max"), FMath::RoundToInt(ULeakItemConfig::Get().MaxBarrier)}}) : FString();
	PlayerHealthBar->SetPercent(FMath::Clamp(Combat.Health / Combat.MaxHealth, 0.f, 1.f));
	PlayerExperienceBar->SetPercent(Mode.SupplyExhausted() ? 1.f : FMath::Clamp(float(Combat.Experience) / ExperienceNeeded, 0.f, 1.f));
	UpdateLabel(WaveStatus, FString::Format(*Config.WaveStatus, FStringFormatNamedArguments{{TEXT("wave"), Mode.Wave().Name}, {TEXT("kills"), Mode.KillCount()}}));
	UpdateLabel(Clock, FString::Printf(TEXT("%d:%02d"), Remaining / 60, Remaining % 60));
	UpdateLabel(BarrierLabel, Barrier);
	BarrierLabel->SetVisibility(Barrier.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	UpdateLabel(SkillStatus, FString::Format(*Config.SkillStatus, FStringFormatNamedArguments{{TEXT("skill"), SkillConfig.Name}, {TEXT("status"), Skill}}));
	const bool bSkillAvailable = Combat.IsCasting() || bReady;
	SkillIcon->SetColorAndOpacity(bSkillAvailable ? FLinearColor::White : Config.CoolingIcon);
	SkillStatus->SetColorAndOpacity(FSlateColor(bSkillAvailable ? Config.SignalYellow : Config.SecondaryText));
	if (LastState == int32(Mode.State()) && LastRewardRevision == Mode.RewardRevision) return;
	LastState = int32(Mode.State());
	LastRewardRevision = Mode.RewardRevision;
	HudStrip->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (Mode.State() == ELeakRunState::Combat)
	{
		Panel->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	Panel->SetVisibility(ESlateVisibility::Visible);
	const bool bSupply = Mode.State() == ELeakRunState::Supply || Mode.State() == ELeakRunState::Chest;
	if (Mode.State() == ELeakRunState::Chest)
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
	}
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		const bool bVisible = bSupply ? Mode.Choices().IsValidIndex(Index) : Index < 2;
		Buttons[Index]->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bVisible) continue;
		ChoiceRecipes[Index]->ClearChildren();
		FString Label;
		if (bSupply)
		{
			const FName Choice = Mode.Choices()[Index];
			Label = Combat.Loadout.Describe(Choice);
			SetLoadoutTexture(ChoiceIcons[Index], FLeakLoadout::IconAsset(Choice), Config.CardIconSize);
			FillCardRecipes(ChoiceRecipes[Index], Combat.Loadout, Choice);
		}
		else
		{
			Label = Index == 0 ? Config.Restart : Config.ReturnToMenu;
			ChoiceIcons[Index]->SetVisibility(ESlateVisibility::Collapsed);
		}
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
		if (Mode->State() == ELeakRunState::Supply || Mode->State() == ELeakRunState::Chest) Mode->ChooseUpgrade(Index);
		else if (Index == 0 || Index == 1) Mode->RestartRun(/*bReturnToMenu=*/Index == 1);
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
