#include "AHGameMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Components/ScrollBox.h"
#include "Components/ScaleBox.h"
#include "Components/SafeZone.h"
#include "Gameplay/Chapter/AHCampaignLevels.h"
#include "Gameplay/Chapter/AHChapterSubsystem.h"
#include "Gameplay/Chapter/AHLevelOneNarrative.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "GameFramework/GameUserSettings.h"
#include "Gameplay/Audio/AHAudioSubsystem.h"
#include "Gameplay/Game/AHCombatPlayerController.h"
#include "Gameplay/UI/AHUIPalette.h"
#include "Platform/AHPlatformManagerSubsystem.h"
#include "Platform/AHPlatformSaveSubsystem.h"
#include "Platform/AHPlayerPreferences.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/SizeBox.h"
#include "Styling/SlateTypes.h"

namespace AHMenuStyle
{
	using AHUIPalette::Ink;
	using AHUIPalette::Bone;
	using AHUIPalette::Amber;
	using AHUIPalette::Cool;
	using AHUIPalette::WithAlpha;

	FSlateFontInfo Font(float Size, bool bBold = false)
	{
		FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
		return Info;
	}

	/** Fill for every button state. The live colour comes from the button's own background tint,
	 *  so keyboard and gamepad focus can light it; Slate styles have no focused state. */
	FButtonStyle ButtonStyle(const FMargin& Padding)
	{
		FButtonStyle Style;
		Style.SetNormal(FSlateColorBrush(FLinearColor::White));
		Style.SetHovered(FSlateColorBrush(FLinearColor::White));
		Style.SetPressed(FSlateColorBrush(FLinearColor::White));
		Style.NormalPadding = Padding;
		Style.PressedPadding = Padding;
		return Style;
	}

	/** Ink that is solid behind the text column and thins out to the right. */
	UTexture2D* MakeGroundTexture(float LeftAlpha, float RightAlpha)
	{
		constexpr int32 Width = 256;
		UTexture2D* Texture = UTexture2D::CreateTransient(Width, 1, PF_B8G8R8A8);
		if (!Texture || !Texture->GetPlatformData() || Texture->GetPlatformData()->Mips.Num() == 0)
		{
			return nullptr;
		}
		Texture->SRGB = true;
		Texture->Filter = TF_Bilinear;
		Texture->AddressX = TA_Clamp;
		Texture->AddressY = TA_Clamp;
		FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
		if (FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE)))
		{
			FColor Pixel = Ink.ToFColorSRGB();
			for (int32 X = 0; X < Width; ++X)
			{
				const float Fade = FMath::SmoothStep(0.30f, 0.95f, static_cast<float>(X) / (Width - 1));
				Pixel.A = static_cast<uint8>(FMath::RoundToInt(FMath::Lerp(LeftAlpha, RightAlpha, Fade) * 255.0f));
				Pixels[X] = Pixel;
			}
		}
		Mip.BulkData.Unlock();
		Texture->UpdateResource();
		return Texture;
	}
}

void UAHGameMenuWidget::InitializeMenu(EAHMenuMode InMode)
{
	Mode = InMode;
	ShowPage(EAHMenuPage::Root);
}

TSharedRef<SWidget> UAHGameMenuWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

UTextBlock* UAHGameMenuWidget::MakeText(const FText& Value, float Size, const FLinearColor& Color, float LetterSpacing)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo Font = AHMenuStyle::Font(Size);
	Font.LetterSpacing = LetterSpacing;
	Text->SetFont(Font);
	Text->SetText(Value);
	Text->SetColorAndOpacity(FSlateColor(Color));
	return Text;
}

UButton* UAHGameMenuWidget::RegisterButton(UButton* Button, UTextBlock* Label, UWidget* Marker, const FLinearColor& RestColor)
{
	Button->SetBackgroundColor(FLinearColor::Transparent);
	Button->OnHovered.AddDynamic(this, &UAHGameMenuWidget::HandleButtonHovered);
	FMenuButton& Entry = MenuButtons.AddDefaulted_GetRef();
	Entry.Button = Button;
	Entry.Label = Label;
	Entry.Marker = Marker;
	Entry.RestColor = RestColor;
	Entry.Page = BuildingPage;
	return Button;
}

UButton* UAHGameMenuWidget::GetPageFocusButton() const
{
	if (CurrentPage == EAHMenuPage::Root && ReturnButton.IsValid())
	{
		return ReturnButton.Get();
	}
	for (const FMenuButton& Entry : MenuButtons)
	{
		if (Entry.Page == CurrentPage && Entry.Button.IsValid())
		{
			return Entry.Button.Get();
		}
	}
	return nullptr;
}

void UAHGameMenuWidget::HandleButtonHovered()
{
	// The mouse moves the same selection the keyboard and gamepad use, so there is only ever one
	// highlighted entry.
	for (const FMenuButton& Entry : MenuButtons)
	{
		UButton* Button = Entry.Button.Get();
		if (Button && Button->IsHovered())
		{
			Button->SetKeyboardFocus();
			return;
		}
	}
}

void UAHGameMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (const FMenuButton& Entry : MenuButtons)
	{
		UButton* Button = Entry.Button.Get();
		if (!Button || Entry.Page != CurrentPage)
		{
			continue;
		}
		const bool bFocused = Button->HasKeyboardFocus();
		const float Fill = Button->IsPressed() ? 0.28f : bFocused ? 0.14f : 0.0f;
		Button->SetBackgroundColor(AHMenuStyle::WithAlpha(AHMenuStyle::Amber, Fill));
		if (UTextBlock* Label = Entry.Label.Get())
		{
			Label->SetColorAndOpacity(FSlateColor(bFocused ? AHMenuStyle::Amber : Entry.RestColor));
		}
		if (UWidget* Marker = Entry.Marker.Get())
		{
			Marker->SetRenderOpacity(bFocused ? 1.0f : 0.0f);
		}
	}
}

FReply UAHGameMenuWidget::NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent)
{
	// The controller focuses the menu itself, and so does a click on empty ground. Hand it on, or
	// arrow keys and a gamepad have nothing to move from.
	if (UButton* Button = GetPageFocusButton())
	{
		return FReply::Handled().SetUserFocus(Button->TakeWidget(), EFocusCause::SetDirectly);
	}
	return Super::NativeOnFocusReceived(InGeometry, InFocusEvent);
}

UButton* UAHGameMenuWidget::MakeMenuButton(const FText& Label, FName Action, UVerticalBox* Container)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetStyle(AHMenuStyle::ButtonStyle(FMargin(0.0f, 0.0f, 18.0f, 0.0f)));

	UHorizontalBox* Content = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	USizeBox* MarkerBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	MarkerBox->SetWidthOverride(3.0f);
	MarkerBox->SetHeightOverride(44.0f);
	MarkerBox->SetRenderOpacity(0.0f);
	UBorder* Marker = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Marker->SetBrushColor(AHMenuStyle::Amber);
	MarkerBox->AddChild(Marker);
	Content->AddChildToHorizontalBox(MarkerBox);
	UTextBlock* Text = MakeText(Label, 21.0f, AHMenuStyle::Bone, 90.0f);
	UHorizontalBoxSlot* TextSlot = Content->AddChildToHorizontalBox(Text);
	TextSlot->SetPadding(FMargin(15.0f, 0.0f, 0.0f, 0.0f));
	TextSlot->SetVerticalAlignment(VAlign_Center);
	Button->AddChild(Content);
	if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Content->Slot))
	{
		ButtonSlot->SetHorizontalAlignment(HAlign_Left);
		ButtonSlot->SetVerticalAlignment(VAlign_Center);
		ButtonSlot->SetPadding(FMargin(0.0f));
	}
	RegisterButton(Button, Text, MarkerBox, AHMenuStyle::Bone);

	UVerticalBoxSlot* BoxSlot = Container->AddChildToVerticalBox(Button);
	BoxSlot->SetPadding(FMargin(0.0f, 2.0f));

	if (Action == TEXT("Primary")) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandlePrimary); PrimaryLabel = Text; }
	else if (Action == TEXT("Continue")) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleContinue); ContinueButton = Button; }
	else if (Action == TEXT("Restart")) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleRestartCheckpoint); }
	else if (Action == TEXT("Controls")) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleControls); }
	else if (Action == TEXT("Options")) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleOptions); }
	else if (Action == TEXT("Briefing")) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleBriefing); }
	else if (Action == TEXT("Exit")) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleExit); }
	else if (Action == TEXT("Back")) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleBack); }
	return Button;
}

void UAHGameMenuWidget::BuildTree()
{
	UOverlay* RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("MenuRoot"));
	WidgetTree->RootWidget = RootOverlay;

	// Ground: solid ink under the text on the left, thinning so the level shows on the right. The
	// front end stays darker because the world behind it may still be streaming in.
	const bool bFrontEnd = Mode == EAHMenuMode::FrontEnd;
	GroundTexture = AHMenuStyle::MakeGroundTexture(bFrontEnd ? 1.0f : 0.94f, bFrontEnd ? 0.62f : 0.30f);
	UWidget* Background = nullptr;
	if (GroundTexture)
	{
		UImage* Gradient = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("MenuBackground"));
		Gradient->SetBrushFromTexture(GroundTexture);
		Background = Gradient;
	}
	else
	{
		UBorder* Flat = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("MenuBackground"));
		Flat->SetBrushColor(AHMenuStyle::WithAlpha(AHMenuStyle::Ink, bFrontEnd ? 1.0f : 0.84f));
		Background = Flat;
	}
	UOverlaySlot* BackgroundSlot = RootOverlay->AddChildToOverlay(Background);
	BackgroundSlot->SetHorizontalAlignment(HAlign_Fill);
	BackgroundSlot->SetVerticalAlignment(VAlign_Fill);

	// Keep the authored composition within the safe viewport on smaller displays.
	USafeZone* SafeZone = WidgetTree->ConstructWidget<USafeZone>(USafeZone::StaticClass());
	UOverlaySlot* SafeSlot = RootOverlay->AddChildToOverlay(SafeZone);
	SafeSlot->SetHorizontalAlignment(HAlign_Fill);
	SafeSlot->SetVerticalAlignment(VAlign_Fill);
	UScaleBox* ScaleBox = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
	ScaleBox->SetStretch(EStretch::ScaleToFit);
	SafeZone->AddChild(ScaleBox);
	USizeBox* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Frame->SetWidthOverride(1100.0f);
	Frame->SetHeightOverride(760.0f);
	ScaleBox->AddChild(Frame);
	UOverlay* Composition = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	Frame->AddChild(Composition);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MenuColumn"));
	UOverlaySlot* ColumnSlot = Composition->AddChildToOverlay(Column);
	ColumnSlot->SetHorizontalAlignment(HAlign_Left);
	ColumnSlot->SetVerticalAlignment(VAlign_Center);
	ColumnSlot->SetPadding(FMargin(72.0f, 0.0f, 0.0f, 0.0f));

	UTextBlock* Title = MakeText(FText::FromString(TEXT("ASHES OF HEAVEN")), 54.0f, AHMenuStyle::Bone, 40.0f);
	Column->AddChildToVerticalBox(Title);
	UTextBlock* Subtitle = MakeText(
		FText::FromString(Mode == EAHMenuMode::FrontEnd ? TEXT("CHAPTER ONE  /  FOR A WHILE") : TEXT("PAUSED  /  FIELD OPERATIONS")),
		14.0f, AHMenuStyle::Amber, 220.0f);
	UVerticalBoxSlot* SubtitleSlot = Column->AddChildToVerticalBox(Subtitle);
	SubtitleSlot->SetPadding(FMargin(2.0f, 6.0f, 0.0f, 0.0f));

	USizeBox* RuleBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	RuleBox->SetWidthOverride(280.0f);
	RuleBox->SetHeightOverride(2.0f);
	UBorder* Rule = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Rule->SetBrushColor(AHMenuStyle::Amber);
	RuleBox->AddChild(Rule);
	UVerticalBoxSlot* RuleSlot = Column->AddChildToVerticalBox(RuleBox);
	RuleSlot->SetPadding(FMargin(2.0f, 16.0f, 0.0f, 22.0f));
	RuleSlot->SetHorizontalAlignment(HAlign_Left);

	USizeBox* PageBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	PageBox->SetWidthOverride(700.0f);
	PageSwitcher = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("MenuPages"));
	PageBox->AddChild(PageSwitcher);
	UVerticalBoxSlot* PageSlot = Column->AddChildToVerticalBox(PageBox);
	PageSlot->SetHorizontalAlignment(HAlign_Left);
	MenuButtons.Reset();
	BuildingPage = EAHMenuPage::Root;
	PageSwitcher->AddChild(BuildRootPage());
	BuildingPage = EAHMenuPage::Controls;
	PageSwitcher->AddChild(BuildControlsPage());
	BuildingPage = EAHMenuPage::Options;
	PageSwitcher->AddChild(BuildOptionsPage());
	BuildingPage = EAHMenuPage::Briefing;
	PageSwitcher->AddChild(BuildBriefingPage());
	// ShowPage may have been called before the tree existed.
	PageSwitcher->SetActiveWidgetIndex(static_cast<int32>(CurrentPage));

	UTextBlock* Footer = MakeText(
		FText::FromString(Mode == EAHMenuMode::FrontEnd
			? TEXT("EREBUS DEFENSE FORCE  /  MOURNER ACTUAL")
			: TEXT("ESC  /  RETURN TO THE FIELD")),
		12.0f, AHMenuStyle::Cool, 180.0f);
	UVerticalBoxSlot* FooterSlot = Column->AddChildToVerticalBox(Footer);
	FooterSlot->SetPadding(FMargin(2.0f, 26.0f, 0.0f, 0.0f));
}

UWidget* UAHGameMenuWidget::BuildRootPage()
{
	UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PageRoot"));
	const UAHChapterSubsystem* Chapter = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr;
	const auto Briefing = AHLevelOneNarrative::GetMissionBriefing(
		Mode == EAHMenuMode::Pause && Chapter ? Chapter->GetStage() : EAHChapterStage::OpeningBlack);
	const TConstArrayView<FAHCampaignLevel> Levels = AHCampaignLevels::GetLevels();
	if (const int32 Level = Mode == EAHMenuMode::Pause && Chapter ? AHCampaignLevels::FindLevel(Chapter->GetStage()) : INDEX_NONE; Levels.IsValidIndex(Level))
	{
		Page->AddChildToVerticalBox(MakeText(FText::FromString(FString::Printf(TEXT("LEVEL %d OF %d  /  %s"), Level + 1, Levels.Num(), Levels[Level].Name)),
			14.0f, AHMenuStyle::Amber, 150.0f))->SetPadding(FMargin(18.0f, 0.0f, 0.0f, 6.0f));
		UTextBlock* Goal = MakeText(FText::FromString(FString(TEXT("GOAL:  ")) + Levels[Level].Goal), 17.0f, AHMenuStyle::Bone, 0.0f);
		Goal->SetAutoWrapText(true);
		Goal->SetWrapTextAt(660.0f);
		Page->AddChildToVerticalBox(Goal)->SetPadding(FMargin(18.0f, 0.0f, 0.0f, 8.0f));
	}
	UTextBlock* Premise = MakeText(Mode == EAHMenuMode::FrontEnd
		? FText::FromString(TEXT("A colony falling silent. A squad still holding on.\nYou are Lucian Vale. Bring your people through the fall of Erebus."))
		: Briefing.Orders, 17.0f, AHMenuStyle::Cool, 0.0f);
	Premise->SetAutoWrapText(true);
	Premise->SetWrapTextAt(660.0f);
	Page->AddChildToVerticalBox(Premise)->SetPadding(FMargin(18.0f, 0.0f, 0.0f, 18.0f));
	const bool bHasSave = GetGameInstance() && GetGameInstance()->GetSubsystem<UAHPlatformSaveSubsystem>()
		&& GetGameInstance()->GetSubsystem<UAHPlatformSaveSubsystem>()->HasSave();

	if (Mode == EAHMenuMode::FrontEnd)
	{
		if (bHasSave)
		{
			MakeMenuButton(FText::FromString(TEXT("CONTINUE")), TEXT("Continue"), Page);
			MakeMenuButton(FText::FromString(TEXT("NEW EXPEDITION")), TEXT("Primary"), Page);
		}
		else
		{
			MakeMenuButton(FText::FromString(TEXT("BEGIN EXPEDITION")), TEXT("Primary"), Page);
		}
	}
	else
	{
		MakeMenuButton(FText::FromString(TEXT("RESUME")), TEXT("Continue"), Page);
		MakeMenuButton(FText::FromString(TEXT("RESTART CHECKPOINT")), TEXT("Restart"), Page);
	}
	MakeMenuButton(FText::FromString(TEXT("MISSION BRIEFING")), TEXT("Briefing"), Page);
	MakeMenuButton(FText::FromString(TEXT("CONTROLS")), TEXT("Controls"), Page);
	MakeMenuButton(FText::FromString(TEXT("OPTIONS")), TEXT("Options"), Page);
	MakeMenuButton(FText::FromString(Mode == EAHMenuMode::FrontEnd ? TEXT("EXIT") : TEXT("EXIT TO DESKTOP")), TEXT("Exit"), Page);
	return Page;
}

UWidget* UAHGameMenuWidget::BuildBriefingPage()
{
	UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PageBriefing"));
	const UAHChapterSubsystem* Chapter = GetGameInstance() ? GetGameInstance()->GetSubsystem<UAHChapterSubsystem>() : nullptr;
	const auto Briefing = AHLevelOneNarrative::GetMissionBriefing(
		Mode == EAHMenuMode::Pause && Chapter ? Chapter->GetStage() : EAHChapterStage::OpeningBlack);
	Page->AddChildToVerticalBox(MakeText(Briefing.Location, 14.0f, AHMenuStyle::Amber, 150.0f));
	USizeBox* ReadingArea = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ReadingArea->SetHeightOverride(340.0f);
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	ReadingArea->AddChild(Scroll);
	Page->AddChildToVerticalBox(ReadingArea)->SetPadding(FMargin(0.0f, 16.0f, 0.0f, 12.0f));
	UVerticalBox* Body = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Scroll->AddChild(Body);
	auto Paragraph = [this, Body](const FText& Value, const FLinearColor& Color, float Size)
	{
		UTextBlock* Text = MakeText(Value, Size, Color, 0.0f);
		Text->SetAutoWrapText(true);
		Text->SetWrapTextAt(650.0f);
		Body->AddChildToVerticalBox(Text)->SetPadding(FMargin(0.0f, 0.0f, 16.0f, 18.0f));
	};
	const TConstArrayView<FAHCampaignLevel> Levels = AHCampaignLevels::GetLevels();
	const bool bInGame = Mode == EAHMenuMode::Pause && Chapter;
	const int32 Level = bInGame ? AHCampaignLevels::FindLevel(Chapter->GetStage()) : 0;
	if (Levels.IsValidIndex(Level))
	{
		Paragraph(FText::FromString(FString::Printf(TEXT("LEVEL %d OF %d  /  %s"), Level + 1, Levels.Num(), Levels[Level].Name)), AHMenuStyle::Cool, 13.0f);
		Paragraph(FText::FromString(FString::Printf(TEXT("GOAL:  %s\nENDS AT:  %s"), Levels[Level].Goal, Levels[Level].End)), AHMenuStyle::Bone, 18.0f);
	}
	Paragraph(Briefing.Situation, AHMenuStyle::Bone, 18.0f);
	Paragraph(Briefing.Orders, AHMenuStyle::Amber, 18.0f);
	Paragraph(FText::FromString(TEXT("LEVELS")), AHMenuStyle::Cool, 13.0f);
	const bool bAllDone = bInGame && Chapter->IsChapterComplete();
	FString Overview;
	for (int32 Index = 0; Index < Levels.Num(); ++Index)
	{
		const TCHAR* State = bAllDone || Index < Level ? TEXT("DONE") : Index == Level ? TEXT("NOW") : TEXT("AHEAD");
		Overview += FString::Printf(TEXT("%s%d   %s   /   %s"), Index > 0 ? TEXT("\n") : TEXT(""), Index + 1, Levels[Index].Name, State);
	}
	Paragraph(FText::FromString(Overview), AHMenuStyle::Bone, 16.0f);
	Paragraph(FText::FromString(TEXT("YOUR SQUAD / COMMAND CHANNEL")), AHMenuStyle::Cool, 13.0f);
	Paragraph(FText::FromString(TEXT("LUCIAN VALE  /  MOURNER ACTUAL\nYou lead the survivors. Your orders can save lives; their cost stays with you.")), AHMenuStyle::Bone, 16.0f);
	Paragraph(FText::FromString(TEXT("MAYA SERRIN  /  COMBAT ENGINEER\nYour squadmate and the voice that challenges an order when people disappear behind the numbers.")), AHMenuStyle::Bone, 16.0f);
	Paragraph(FText::FromString(TEXT("ADMIRAL SAEL VAREK  /  DEFENSE FLEET\nYour link to orbit. He sees a war larger than District Nine, and tells you only what he thinks you need.")), AHMenuStyle::Bone, 16.0f);
	Paragraph(FText::FromString(TEXT("IVO REN  /  MANTICORE PILOT\nYour ride through the collapse. He uses humor to keep the channel human while the world comes apart.")), AHMenuStyle::Bone, 16.0f);
	MakeMenuButton(FText::FromString(TEXT("BACK")), TEXT("Back"), Page);
	return Page;
}

UWidget* UAHGameMenuWidget::BuildControlsPage()
{
	UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PageControls"));
	const TCHAR* Rows[][2] = {
		{TEXT("MOVE"), TEXT("W  A  S  D")},
		{TEXT("LOOK"), TEXT("MOUSE")},
		{TEXT("FIRE"), TEXT("LEFT MOUSE")},
		{TEXT("AIM DOWN SIGHTS"), TEXT("RIGHT MOUSE")},
		{TEXT("RELOAD"), TEXT("R")},
		{TEXT("SPRINT"), TEXT("LEFT SHIFT")},
		{TEXT("JUMP"), TEXT("SPACE")},
		{TEXT("CROUCH"), TEXT("LEFT CTRL")},
		{TEXT("MELEE"), TEXT("V")},
		{TEXT("GRENADE"), TEXT("G")},
		{TEXT("INTERACT"), TEXT("E")},
		{TEXT("MAP"), TEXT("M")},
		{TEXT("MENU"), TEXT("ESC")},
	};
	for (const auto& Row : Rows)
	{
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock* Action = MakeText(FText::FromString(Row[0]), 15.0f, AHMenuStyle::Cool, 90.0f);
		UTextBlock* Key = MakeText(FText::FromString(Row[1]), 15.0f, AHMenuStyle::Bone, 90.0f);
		UHorizontalBoxSlot* ActionSlot = Line->AddChildToHorizontalBox(Action);
		ActionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Line->AddChildToHorizontalBox(Key);
		UVerticalBoxSlot* LineSlot = Page->AddChildToVerticalBox(Line);
		LineSlot->SetPadding(FMargin(2.0f, 5.0f, 40.0f, 5.0f));
	}
	MakeMenuButton(FText::FromString(TEXT("BACK")), TEXT("Back"), Page);
	return Page;
}

UWidget* UAHGameMenuWidget::BuildOptionsPage()
{
	UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PageOptions"));

	auto AddOptionRow = [this, Page](const TCHAR* Label, TObjectPtr<UTextBlock>& ValueOut, TFunction<void(UButton*, bool)> Bind)
	{
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UTextBlock* Name = MakeText(FText::FromString(Label), 15.0f, AHMenuStyle::Cool, 90.0f);
		UHorizontalBoxSlot* NameSlot = Line->AddChildToHorizontalBox(Name);
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);

		auto MakeArrow = [this](const TCHAR* Glyph)
		{
			UButton* Arrow = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			Arrow->SetStyle(AHMenuStyle::ButtonStyle(FMargin(14.0f, 3.0f)));
			UTextBlock* GlyphText = MakeText(FText::FromString(Glyph), 16.0f, AHMenuStyle::Amber, 0.0f);
			Arrow->AddChild(GlyphText);
			RegisterButton(Arrow, GlyphText, nullptr, AHMenuStyle::Cool);
			return Arrow;
		};
		UButton* Left = MakeArrow(TEXT("<"));
		Line->AddChildToHorizontalBox(Left);
		ValueOut = MakeText(FText::GetEmpty(), 15.0f, AHMenuStyle::Bone, 60.0f);
		ValueOut->SetJustification(ETextJustify::Center);
		// Fixed width, or the arrows slide under the cursor as the value changes length.
		USizeBox* ValueBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ValueBox->SetWidthOverride(170.0f);
		ValueBox->AddChild(ValueOut);
		UHorizontalBoxSlot* ValueSlot = Line->AddChildToHorizontalBox(ValueBox);
		ValueSlot->SetVerticalAlignment(VAlign_Center);
		UButton* Right = MakeArrow(TEXT(">"));
		Line->AddChildToHorizontalBox(Right);
		Bind(Left, false);
		Bind(Right, true);
		UVerticalBoxSlot* LineSlot = Page->AddChildToVerticalBox(Line);
		LineSlot->SetPadding(FMargin(2.0f, 3.0f, 40.0f, 3.0f));
	};

	AddOptionRow(TEXT("MASTER VOLUME"), VolumeValue, [this](UButton* Button, bool bRight)
	{
		if (bRight) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleVolumeUp); }
		else { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleVolumeDown); }
	});
	AddOptionRow(TEXT("LOOK SENSITIVITY"), SensitivityValue, [this](UButton* Button, bool bRight)
	{
		if (bRight) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleSensitivityUp); }
		else { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleSensitivityDown); }
	});
	AddOptionRow(TEXT("INVERT LOOK Y"), InvertLookValue, [this](UButton* Button, bool)
	{
		Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleToggleInvertLook);
	});
	AddOptionRow(TEXT("FIELD OF VIEW"), FieldOfViewValue, [this](UButton* Button, bool bRight)
	{
		if (bRight) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleFieldOfViewUp); }
		else { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleFieldOfViewDown); }
	});
	AddOptionRow(TEXT("REDUCE FLASHES"), ReduceFlashesValue, [this](UButton* Button, bool)
	{
		Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleToggleReduceFlashes);
	});
	AddOptionRow(TEXT("WINDOW MODE"), WindowModeValue, [this](UButton* Button, bool bRight)
	{
		if (bRight) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleWindowModeNext); }
		else { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleWindowModePrevious); }
	});
	AddOptionRow(TEXT("QUALITY"), QualityValue, [this](UButton* Button, bool bRight)
	{
		if (bRight) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleQualityUp); }
		else { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleQualityDown); }
	});
	AddOptionRow(TEXT("RESOLUTION SCALE"), ResolutionValue, [this](UButton* Button, bool bRight)
	{
		if (bRight) { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleResolutionUp); }
		else { Button->OnClicked.AddDynamic(this, &UAHGameMenuWidget::HandleResolutionDown); }
	});

	MakeMenuButton(FText::FromString(TEXT("BACK")), TEXT("Back"), Page);
	RefreshOptionRows();
	return Page;
}

void UAHGameMenuWidget::RefreshOptionRows()
{
	// Read before the GameUserSettings guard: these rows are stored in our own config sections and
	// must still render if the engine settings object is unavailable.
	auto SetValue = [](UTextBlock* Text, const FString& Value)
	{
		if (Text)
		{
			Text->SetText(FText::FromString(Value));
		}
	};
	SetValue(VolumeValue, FString::Printf(TEXT("%d%%"), FMath::RoundToInt(AHPlayerPreferences::GetMasterVolume() * 100.0f)));
	SetValue(SensitivityValue, FString::Printf(TEXT("%.1f"), AHPlayerPreferences::GetLookSensitivity()));
	SetValue(FieldOfViewValue, FString::Printf(TEXT("%d"), FMath::RoundToInt(AHPlayerPreferences::GetFieldOfView())));
	SetValue(ReduceFlashesValue, AHPlayerPreferences::GetReduceFlashes() ? TEXT("ON") : TEXT("OFF"));
	if (InvertLookValue)
	{
		InvertLookValue->SetText(FText::FromString(
			UAHPlatformManagerSubsystem::IsLookYInverted() ? TEXT("ON") : TEXT("OFF")));
	}
	UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!Settings)
	{
		return;
	}
	if (WindowModeValue)
	{
		const EWindowMode::Type ModeValue = Settings->GetFullscreenMode();
		WindowModeValue->SetText(FText::FromString(
			ModeValue == EWindowMode::Fullscreen ? TEXT("FULLSCREEN") :
			ModeValue == EWindowMode::WindowedFullscreen ? TEXT("BORDERLESS") : TEXT("WINDOWED")));
	}
	if (QualityValue)
	{
		static const TCHAR* Names[] = {TEXT("LOW"), TEXT("MEDIUM"), TEXT("HIGH"), TEXT("EPIC"), TEXT("CINEMATIC")};
		const int32 Level = Settings->GetOverallScalabilityLevel();
		QualityValue->SetText(FText::FromString(
			(Level >= 0 && Level <= 4) ? Names[Level] : TEXT("CUSTOM")));
	}
	if (ResolutionValue)
	{
		// Out params: normalized [0..1], value [%], min [%], max [%] — display the percent value.
		float Normalized = 0.0f, ScaleValue = 100.0f, MinScale = 0.0f, MaxScale = 0.0f;
		Settings->GetResolutionScaleInformationEx(Normalized, ScaleValue, MinScale, MaxScale);
		ResolutionValue->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(ScaleValue))));
	}
}

void UAHGameMenuWidget::ShowPage(EAHMenuPage Page)
{
	if (CurrentPage == EAHMenuPage::Root && Page != EAHMenuPage::Root)
	{
		ReturnButton.Reset();
		for (const FMenuButton& Entry : MenuButtons)
		{
			if (Entry.Page == EAHMenuPage::Root && Entry.Button.IsValid() && Entry.Button->HasKeyboardFocus())
			{
				ReturnButton = Entry.Button;
			}
		}
	}
	CurrentPage = Page;
	if (PageSwitcher)
	{
		PageSwitcher->SetActiveWidgetIndex(static_cast<int32>(Page));
	}
	if (Page == EAHMenuPage::Options)
	{
		RefreshOptionRows();
	}
	// The button that was focused has just been hidden with its page.
	if (UButton* Button = IsInViewport() ? GetPageFocusButton() : nullptr)
	{
		Button->SetKeyboardFocus();
	}
}

AAHCombatPlayerController* UAHGameMenuWidget::GetOwningCombatController() const
{
	return Cast<AAHCombatPlayerController>(GetOwningPlayer());
}

bool UAHGameMenuWidget::ActivateAction(const FString& ActionName)
{
	if (ActionName.Equals(TEXT("Primary"), ESearchCase::IgnoreCase)) { HandlePrimary(); return true; }
	if (ActionName.Equals(TEXT("Continue"), ESearchCase::IgnoreCase)) { HandleContinue(); return true; }
	if (ActionName.Equals(TEXT("Restart"), ESearchCase::IgnoreCase)) { HandleRestartCheckpoint(); return true; }
	if (ActionName.Equals(TEXT("Controls"), ESearchCase::IgnoreCase)) { HandleControls(); return true; }
	if (ActionName.Equals(TEXT("Options"), ESearchCase::IgnoreCase)) { HandleOptions(); return true; }
	if (ActionName.Equals(TEXT("Briefing"), ESearchCase::IgnoreCase)) { HandleBriefing(); return true; }
	if (ActionName.Equals(TEXT("Back"), ESearchCase::IgnoreCase)) { HandleBack(); return true; }
	if (ActionName.Equals(TEXT("Exit"), ESearchCase::IgnoreCase)) { HandleExit(); return true; }
	return false;
}

FReply UAHGameMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right)
	{
		// Held down, the key that opened the menu repeats into it, and the one that closed it would
		// repeat into the game and open it again. So the menu closes on the release.
		if (InKeyEvent.IsRepeat())
		{
			return FReply::Handled();
		}
		if (CurrentPage != EAHMenuPage::Root)
		{
			HandleBack();
			return FReply::Handled();
		}
		if (Mode == EAHMenuMode::Pause)
		{
			ClosingKey = Key;
			return FReply::Handled();
		}
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UAHGameMenuWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (ClosingKey.IsValid() && InKeyEvent.GetKey() == ClosingKey)
	{
		ClosingKey = EKeys::Invalid;
		HandleContinue();
		return FReply::Handled();
	}
	return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}

namespace
{
	void PlayMenuClick(const UUserWidget* Widget)
	{
		if (UWorld* World = Widget ? Widget->GetWorld() : nullptr)
		{
			if (UAHAudioSubsystem* Audio = World->GetSubsystem<UAHAudioSubsystem>())
			{
				Audio->PlayUICue(EAHAudioCue::Objective, 0.55f, 1.15f);
			}
		}
	}
}

void UAHGameMenuWidget::HandlePrimary()
{
	PlayMenuClick(this);
	if (AAHCombatPlayerController* Controller = GetOwningCombatController())
	{
		Controller->MenuStartNewGame();
	}
}

void UAHGameMenuWidget::HandleContinue()
{
	PlayMenuClick(this);
	if (AAHCombatPlayerController* Controller = GetOwningCombatController())
	{
		Controller->CloseGameMenu();
	}
}

void UAHGameMenuWidget::HandleRestartCheckpoint()
{
	PlayMenuClick(this);
	if (AAHCombatPlayerController* Controller = GetOwningCombatController())
	{
		Controller->CloseGameMenu();
		Controller->ReloadCheckpoint();
	}
}

void UAHGameMenuWidget::HandleControls()
{
	PlayMenuClick(this);
	ShowPage(EAHMenuPage::Controls);
}

void UAHGameMenuWidget::HandleOptions()
{
	PlayMenuClick(this);
	ShowPage(EAHMenuPage::Options);
}

void UAHGameMenuWidget::HandleBack()
{
	PlayMenuClick(this);
	ShowPage(EAHMenuPage::Root);
}

void UAHGameMenuWidget::HandleBriefing()
{
	PlayMenuClick(this);
	ShowPage(EAHMenuPage::Briefing);
}

void UAHGameMenuWidget::HandleExit()
{
	PlayMenuClick(this);
	if (AAHCombatPlayerController* Controller = GetOwningCombatController())
	{
		Controller->MenuExitGame();
	}
}

void UAHGameMenuWidget::FinishOptionChange()
{
	PlayMenuClick(this);
	RefreshOptionRows();
}

void UAHGameMenuWidget::StepWindowMode(int32 Direction)
{
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		static const EWindowMode::Type Modes[] = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };
		constexpr int32 Count = UE_ARRAY_COUNT(Modes);
		int32 Index = 0;
		for (int32 Candidate = 0; Candidate < Count; ++Candidate)
		{
			if (Modes[Candidate] == Settings->GetFullscreenMode())
			{
				Index = Candidate;
			}
		}
		Settings->SetFullscreenMode(Modes[(Index + Direction + Count) % Count]);
		Settings->ApplySettings(false);
		Settings->SaveSettings();
	}
	FinishOptionChange();
}

void UAHGameMenuWidget::StepQuality(int32 Direction)
{
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		// Both arrows used to move up, so stepping back one level meant going all the way round.
		const int32 Next = (FMath::Clamp(Settings->GetOverallScalabilityLevel(), 0, 3) + Direction + 4) % 4;
		Settings->SetOverallScalabilityLevel(Next);
		Settings->ApplySettings(false);
		Settings->SaveSettings();
		UAHPlatformManagerSubsystem::SetChosenQuality(Next);
	}
	FinishOptionChange();
}

void UAHGameMenuWidget::HandleWindowModePrevious() { StepWindowMode(-1); }
void UAHGameMenuWidget::HandleWindowModeNext() { StepWindowMode(1); }
void UAHGameMenuWidget::HandleQualityDown() { StepQuality(-1); }
void UAHGameMenuWidget::HandleQualityUp() { StepQuality(1); }

void UAHGameMenuWidget::HandleToggleInvertLook()
{
	UAHPlatformManagerSubsystem::SetLookYInverted(!UAHPlatformManagerSubsystem::IsLookYInverted());
	FinishOptionChange();
}

void UAHGameMenuWidget::HandleToggleReduceFlashes()
{
	AHPlayerPreferences::SetReduceFlashes(!AHPlayerPreferences::GetReduceFlashes());
	FinishOptionChange();
}

void UAHGameMenuWidget::HandleVolumeDown()
{
	AHPlayerPreferences::SetMasterVolume(AHPlayerPreferences::GetMasterVolume() - 0.1f);
	FinishOptionChange();
}

void UAHGameMenuWidget::HandleVolumeUp()
{
	AHPlayerPreferences::SetMasterVolume(AHPlayerPreferences::GetMasterVolume() + 0.1f);
	FinishOptionChange();
}

void UAHGameMenuWidget::HandleSensitivityDown()
{
	AHPlayerPreferences::SetLookSensitivity(AHPlayerPreferences::GetLookSensitivity() - 0.1f);
	FinishOptionChange();
}

void UAHGameMenuWidget::HandleSensitivityUp()
{
	AHPlayerPreferences::SetLookSensitivity(AHPlayerPreferences::GetLookSensitivity() + 0.1f);
	FinishOptionChange();
}

void UAHGameMenuWidget::HandleFieldOfViewDown()
{
	AHPlayerPreferences::SetFieldOfView(AHPlayerPreferences::GetFieldOfView() - 5.0f);
	FinishOptionChange();
}

void UAHGameMenuWidget::HandleFieldOfViewUp()
{
	AHPlayerPreferences::SetFieldOfView(AHPlayerPreferences::GetFieldOfView() + 5.0f);
	FinishOptionChange();
}

void UAHGameMenuWidget::HandleResolutionDown()
{
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		float Normalized = 0.0f, ScaleValue = 100.0f, MinScale = 0.0f, MaxScale = 0.0f;
		Settings->GetResolutionScaleInformationEx(Normalized, ScaleValue, MinScale, MaxScale);
		Settings->SetResolutionScaleValueEx(FMath::Clamp(ScaleValue - 10.0f, 50.0f, 100.0f));
		Settings->ApplySettings(false);
		Settings->SaveSettings();
	}
	PlayMenuClick(this);
	RefreshOptionRows();
}

void UAHGameMenuWidget::HandleResolutionUp()
{
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		float Normalized = 0.0f, ScaleValue = 100.0f, MinScale = 0.0f, MaxScale = 0.0f;
		Settings->GetResolutionScaleInformationEx(Normalized, ScaleValue, MinScale, MaxScale);
		Settings->SetResolutionScaleValueEx(FMath::Clamp(ScaleValue + 10.0f, 50.0f, 100.0f));
		Settings->ApplySettings(false);
		Settings->SaveSettings();
	}
	PlayMenuClick(this);
	RefreshOptionRows();
}
