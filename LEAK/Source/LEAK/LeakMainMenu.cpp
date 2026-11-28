#include "LeakArenaWidget.h"

#include "LeakArenaMode.h"
#include "LeakMapConfig.h"
#include "LeakHudConfig.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ComboBoxString.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

namespace
{
void PlaceMenuWidget(UCanvasPanel* Canvas, UWidget* Child, FVector2D Position, FVector2D Size)
{
	auto* Slot = Canvas->AddChildToCanvas(Child);
	Slot->SetPosition(Position);
	Slot->SetSize(Size);
}
}

void ULeakArenaWidget::BuildMainMenu(int32 MapIndex, ETerminalPage InitialPage)
{
	const auto& Hud = ULeakHudConfig::Get();
	auto* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>();
	const auto* Active = ULeakOperatorConfig::Get().Find(Mode->SelectedOperator);
	if (!Active) return;
	const auto& Controls = ULeakArenaConfig::Get();
	const FVector2D DesignSize = Hud.MenuDesignSize;
	const FLinearColor Ink = FLinearColor::FromSRGBColor(Hud.MenuInk);
	const FLinearColor Paper = FLinearColor::FromSRGBColor(Hud.MenuPaper);
	const FLinearColor Muted = FLinearColor::FromSRGBColor(Hud.MenuMuted);
	const FLinearColor Signal = FLinearColor::FromSRGBColor(Hud.MenuSignal);
	const auto& Items = ULeakItemConfig::Get();

	MainMenu = WidgetTree->ConstructWidget<UBorder>();
	MainMenu->SetBrushColor(Ink);
	MainMenu->SetPadding(FMargin(0));
	auto* RootSlot = CastChecked<UOverlay>(WidgetTree->RootWidget)->AddChildToOverlay(MainMenu);
	RootSlot->SetHorizontalAlignment(HAlign_Fill);
	RootSlot->SetVerticalAlignment(VAlign_Fill);

	auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
	Scale->SetStretch(EStretch::ScaleToFit);
	MainMenu->SetContent(Scale);
	auto* Page = WidgetTree->ConstructWidget<USizeBox>();
	Page->SetWidthOverride(DesignSize.X);
	Page->SetHeightOverride(DesignSize.Y);
	Scale->SetContent(Page);
	auto* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	Page->SetContent(Canvas);

	const FString ArtPath = Active->IsTalulah() ? FPaths::ProjectContentDir() / Hud.MenuBackground
		: FPaths::ProjectContentDir() / TEXT("UI/MainMenu") / (Active->Id.ToString() + TEXT("Terminal.jpg"));
	if (UTexture2D* Texture = FImageUtils::ImportFileAsTexture2D(ArtPath))
	{
		auto* Art = WidgetTree->ConstructWidget<UImage>();
		Art->SetBrushFromTexture(Texture);
		Art->SetVisibility(ESlateVisibility::HitTestInvisible);
		PlaceMenuWidget(Canvas, Art, FVector2D::ZeroVector, DesignSize);
	}

	auto AddText = [&](UCanvasPanel* Parent, FVector2D Position, const FString& Value, int32 Points,
		FLinearColor Color, FName Face = NAME_None, int32 Spacing = 0)
	{
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = Points;
		Font.LetterSpacing = Spacing;
		if (!Face.IsNone()) Font.TypefaceFontName = Face;
		Label->SetFont(Font);
		Label->SetColorAndOpacity(FSlateColor(Color));
		Label->SetText(FText::FromString(Value));
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		auto* TextSlot = Parent->AddChildToCanvas(Label);
		TextSlot->SetAutoSize(true);
		TextSlot->SetPosition(Position);
		return Label;
	};

	AddText(Canvas, {110, 24}, TEXT("RHODES ISLAND"), 20, Paper, TEXT("Bold"), 100);
	AddText(Canvas, {1218, 31}, TEXT("PRTS  /  LEAK"), 13, Muted, TEXT("Bold"), 125);
	AddText(Canvas, {54, 562}, TEXT("出战干员"), 14, Signal);
	AddText(Canvas, {49, 583}, Active->Id.ToString().ToUpper(), 62, Paper, TEXT("Bold"));
	AddText(Canvas, {56, 683}, Active->Name, 22, Paper);

	auto* Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>();
	TerminalPages = Pages;
	PlaceMenuWidget(Canvas, Pages, {850, 150}, {534, 580});
	auto AddPage = [&](const TCHAR* English, const TCHAR* Title)
	{
		auto* Content = WidgetTree->ConstructWidget<UCanvasPanel>();
		Pages->AddChild(Content);
		AddText(Content, {4, 6}, English, 14, Signal, TEXT("Bold"), 185);
		AddText(Content, {0, 32}, Title, 48, Paper, TEXT("Bold"));
		return Content;
	};
	auto* Home = AddPage(TEXT("FIELD OPERATIONS"), TEXT("作战终端"));
	auto* Stages = AddPage(TEXT("STAGE SELECT"), TEXT("关卡选择"));
	auto* Operators = AddPage(TEXT("OPERATOR SELECT"), TEXT("干员选择"));

	auto AddCard = [&](UCanvasPanel* Parent, float Top, bool bPrimary, const TCHAR* English,
		const FString& Title, const FString& Detail, FSimpleDelegate Action)
	{
		const FLinearColor TextColor = bPrimary ? Ink : Paper;
		const FLinearColor Surface = bPrimary ? Paper : FLinearColor::FromSRGBColor(Hud.MenuSecondary);
		auto* Button = WidgetTree->ConstructWidget<ULeakChoiceButton>();
		Button->Configure(MoveTemp(Action));
		FButtonStyle Style = Button->GetStyle();
		Style.SetNormal(FSlateColorBrush(Surface));
		Style.SetHovered(FSlateColorBrush(bPrimary ? Signal : FLinearColor::FromSRGBColor(Hud.MenuSecondaryHover)));
		Style.SetPressed(FSlateColorBrush(bPrimary ? FLinearColor::FromSRGBColor(Hud.MenuPrimaryPressed) : Ink));
		Style.SetNormalPadding(FMargin(0));
		Style.SetPressedPadding(FMargin(0));
		Button->SetStyle(Style);
		PlaceMenuWidget(Parent, Button, {0, Top}, {534, 142});

		auto* Face = WidgetTree->ConstructWidget<UCanvasPanel>();
		Face->SetVisibility(ESlateVisibility::HitTestInvisible);
		auto* FaceSlot = CastChecked<UButtonSlot>(Button->AddChild(Face));
		FaceSlot->SetPadding(FMargin(0));
		FaceSlot->SetHorizontalAlignment(HAlign_Fill);
		FaceSlot->SetVerticalAlignment(VAlign_Fill);
		AddText(Face, {24, 15}, English, 12, TextColor, TEXT("Bold"), 155);
		AddText(Face, {22, 39}, Title, 29, TextColor, TEXT("Bold"));
		AddText(Face, {24, 99}, Detail, 14, TextColor);
		AddText(Face, {473, 47}, TEXT("→"), 25, TextColor);
		return Button;
	};
	auto GoTo = [&](ETerminalPage Destination)
	{
		return FSimpleDelegate::CreateUObject(this, &ULeakArenaWidget::ShowTerminalPage, Destination);
	};
	HomeFocus = AddCard(Home, 189, true, TEXT("STAGES"), TEXT("关卡选择"), TEXT("选择战场与作战模式"), GoTo(ETerminalPage::Stages));
	AddCard(Home, 343, false, TEXT("OPERATORS"), TEXT("干员选择"), FString(TEXT("当前出战   /   ")) + Active->Name, GoTo(ETerminalPage::Operators));

	AddText(Stages, {4, 127}, TEXT("作战区域"), 17, Muted);
	auto* Picker = WidgetTree->ConstructWidget<UComboBoxString>();
	StagePicker = Picker;
	for (const FLeakMapTheme& Theme : ULeakMapConfig::Get().Themes)
		Picker->AddOption(Theme.Name);
	Picker->SetSelectedIndex(MapIndex);
	PlaceMenuWidget(Stages, Picker, {135, 118}, {399, 49});
	auto* ModeList = WidgetTree->ConstructWidget<UScrollBox>();
	PlaceMenuWidget(Stages, ModeList, {0, 189}, {534, 300});
	bool bFirstMode = true;
	for (const FLeakRunRules& Rules : ULeakRunConfig::Get().Modes)
	{
		auto* Row = WidgetTree->ConstructWidget<USizeBox>();
		Row->SetHeightOverride(154);
		ModeList->AddChild(Row);
		auto* CardCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		Row->SetContent(CardCanvas);
		TArray<FString> Equipment;
		for (FName Item : Rules.StartingItems)
			Equipment.Add(Items.Item(Active->ResolveItem(Item)).Name);
		AddCard(CardCanvas, 0, bFirstMode, *Rules.MenuLabel,
			Rules.DisplayName, FString(TEXT("初始装备   /   ")) + FString::Join(Equipment, TEXT(" · ")),
			FSimpleDelegate::CreateUObject(this, &ULeakArenaWidget::DeployStage, Rules.Id));
		bFirstMode = false;
	}
	StageError = AddText(Stages, {4, 492}, FString(), 15, Signal);

	auto* List = WidgetTree->ConstructWidget<UScrollBox>();
	PlaceMenuWidget(Operators, List, {0, 126}, {534, 389});
	for (const FLeakOperator& Candidate : ULeakOperatorConfig::Get().Roster)
	{
		auto* Row = WidgetTree->ConstructWidget<USizeBox>();
		Row->SetHeightOverride(150);
		List->AddChild(Row);
		auto* CardCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		Row->SetContent(CardCanvas);
		const FString Detail = Items.Item(Candidate.Weapon).Name + TEXT("   /   ") + Candidate.Skill().Name;
		const bool bSelected = Candidate.Id == Active->Id;
		auto* Button = AddCard(CardCanvas, 0, bSelected, *Candidate.Id.ToString().ToUpper(),
			Candidate.Name + TEXT("   ·   ") + Candidate.Role, Detail,
			FSimpleDelegate::CreateUObject(this, &ULeakArenaWidget::ChooseOperator, Candidate.Id));
		if (bSelected) OperatorFocus = Button;
	}
	for (UCanvasPanel* Subpage : {Stages, Operators})
	{
		auto* Back = WidgetTree->ConstructWidget<ULeakChoiceButton>();
		Back->Configure(GoTo(ETerminalPage::Home));
		auto* BackLabel = WidgetTree->ConstructWidget<UTextBlock>();
		BackLabel->SetText(FText::FromString(TEXT("←  返回主界面")));
		BackLabel->SetFontSize(17);
		Back->SetContent(BackLabel);
		PlaceMenuWidget(Subpage, Back, {0, 530}, {186, 46});
	}

	AddText(Canvas, {52, 763}, TEXT("作战操作"), 15, Muted);
	AddText(Canvas, {202, 763}, Controls.ForwardKey.GetDisplayName().ToString() + Controls.LeftKey.GetDisplayName().ToString() + Controls.BackKey.GetDisplayName().ToString() + Controls.RightKey.GetDisplayName().ToString(), 16, Paper, TEXT("Bold"), 90);
	AddText(Canvas, {291, 763}, TEXT("移动"), 15, Muted);
	AddText(Canvas, {397, 763}, Controls.CastKey.GetDisplayName().ToString(), 16, Paper, TEXT("Bold"), 90);
	AddText(Canvas, {493, 763}, Active->Skill().Name, 15, Muted);
	ShowTerminalPage(InitialPage);
}

void ULeakArenaWidget::ChooseOperator(FName Id)
{
	auto* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>();
	if (!Mode || Mode->State() != ELeakRunState::SelectMode || !MainMenu) return;
	const int32 MapIndex = StagePicker->GetSelectedIndex();
	Mode->SelectedOperator = Id;
	MainMenu->RemoveFromParent();
	BuildMainMenu(MapIndex, ETerminalPage::Stages);
}

void ULeakArenaWidget::ShowTerminalPage(ETerminalPage Page)
{
	if (!TerminalPages.IsValid()) return;
	TerminalPages->SetActiveWidgetIndex(static_cast<int32>(Page));
	StageError->SetText(FText::GetEmpty());
	UWidget* Focus = HomeFocus.Get();
	if (Page == ETerminalPage::Stages) Focus = StagePicker.Get();
	if (Page == ETerminalPage::Operators) Focus = OperatorFocus.Get();
	if (Focus) Focus->SetUserFocus(GetOwningPlayer());
}

void ULeakArenaWidget::DeployStage(FName ModeId)
{
	auto* Mode = GetWorld()->GetAuthGameMode<ALeakArenaMode>();
	if (!Mode || Mode->State() != ELeakRunState::SelectMode || !StagePicker.IsValid()) return;
	if (!Mode->SelectStage(StagePicker->GetSelectedIndex()))
		StageError->SetText(FText::FromString(TEXT("战场资源未就绪，请重试或选择其他战场")));
	else if (!Mode->StartRun(ModeId))
		StageError->SetText(FText::FromString(TEXT("作战配置或干员模型未就绪，请检查资源导入")));
}
