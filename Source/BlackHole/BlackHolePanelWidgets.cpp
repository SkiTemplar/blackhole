#include "BlackHolePanelWidgets.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor LabelColor(0.50f, 0.54f, 0.61f);
	const FLinearColor ValueColor(0.92f, 0.93f, 0.95f);
	const FLinearColor AccentColor(1.0f, 0.46f, 0.12f);
	const FLinearColor TrackColor(0.055f, 0.062f, 0.075f);
	const FLinearColor RaisedColor(0.022f, 0.026f, 0.034f);
	const FLinearColor RaisedHoverColor(0.045f, 0.052f, 0.066f);
	const FLinearColor OutlineColor(0.09f, 0.10f, 0.12f);
	const FLinearColor BackgroundColor(0.006f, 0.0075f, 0.011f, 0.90f);

	FSlateFontInfo PanelFont(const TCHAR* Style, int32 Size, int32 LetterSpacing = 0)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Style, Size);
		Font.LetterSpacing = LetterSpacing;
		return Font;
	}

	const FSliderStyle& SliderStyle()
	{
		// La barra la pinta el SProgressBar de debajo; aquí solo se ve el tirador.
		static const FVector2f ThumbSize(11.0f, 11.0f);
		static const FSliderStyle Style = FSliderStyle(FCoreStyle::Get().GetWidgetStyle<FSliderStyle>("Slider"))
			.SetNormalBarImage(FSlateNoResource())
			.SetHoveredBarImage(FSlateNoResource())
			.SetNormalThumbImage(FSlateRoundedBoxBrush(ValueColor, 5.5f, ThumbSize))
			.SetHoveredThumbImage(FSlateRoundedBoxBrush(AccentColor, 5.5f, ThumbSize));
		return Style;
	}

	const FProgressBarStyle& TrackStyle()
	{
		static const FProgressBarStyle Style = FProgressBarStyle()
			.SetBackgroundImage(FSlateColorBrush(TrackColor))
			.SetFillImage(FSlateColorBrush(FLinearColor::White))
			.SetMarqueeImage(FSlateNoResource())
			.SetEnableFillAnimation(false);
		return Style;
	}

	const FCheckBoxStyle& ToggleStyle()
	{
		static const FVector2f Size(13.0f, 13.0f);
		static const FCheckBoxStyle Style = []
		{
			const FSlateRoundedBoxBrush Off(RaisedColor, 3.0f, OutlineColor, 1.0f, Size);
			const FSlateRoundedBoxBrush OffHover(RaisedHoverColor, 3.0f, LabelColor, 1.0f, Size);
			const FSlateRoundedBoxBrush On(AccentColor, 3.0f, AccentColor, 1.0f, Size);
			return FCheckBoxStyle(FCoreStyle::Get().GetWidgetStyle<FCheckBoxStyle>("Checkbox"))
				.SetUncheckedImage(Off).SetUncheckedHoveredImage(OffHover).SetUncheckedPressedImage(OffHover)
				.SetCheckedImage(On).SetCheckedHoveredImage(On).SetCheckedPressedImage(On);
		}();
		return Style;
	}

	const FButtonStyle& ButtonStyle()
	{
		static const FButtonStyle Style = FButtonStyle()
			.SetNormal(FSlateRoundedBoxBrush(RaisedColor, 5.0f, OutlineColor, 1.0f))
			.SetHovered(FSlateRoundedBoxBrush(RaisedHoverColor, 5.0f, LabelColor, 1.0f))
			.SetPressed(FSlateRoundedBoxBrush(TrackColor, 5.0f, AccentColor, 1.0f))
			.SetNormalPadding(FMargin(0.0f)).SetPressedPadding(FMargin(0.0f));
		return Style;
	}

	const FButtonStyle& HeaderStyle()
	{
		static const FButtonStyle Style = FButtonStyle()
			.SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource())
			.SetNormalPadding(FMargin(0.0f)).SetPressedPadding(FMargin(0.0f));
		return Style;
	}

	TSharedRef<STextBlock> MakeLabel(const FString& Text)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(PanelFont(TEXT("Regular"), 9)).ColorAndOpacity(LabelColor);
	}

	TSharedRef<STextBlock> MakeValueText(TFunction<FString()> Getter)
	{
		return SNew(STextBlock).Font(PanelFont(TEXT("Mono"), 9)).ColorAndOpacity(ValueColor)
			.Text_Lambda([Getter = MoveTemp(Getter)] { return FText::FromString(Getter()); });
	}

	TSharedRef<SWidget> MakeRow(const TSharedRef<SWidget>& Left, const TSharedRef<SWidget>& Right)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[Left]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Right];
	}

	double ToAlpha(const BlackHolePanelWidgets::FSliderRange& R, double Value)
	{
		return R.bLogarithmic
			? FMath::Loge(Value / R.Min) / FMath::Loge(R.Max / R.Min)
			: (Value - R.Min) / (R.Max - R.Min);
	}

	double FromAlpha(const BlackHolePanelWidgets::FSliderRange& R, double Alpha)
	{
		return R.bLogarithmic ? R.Min * FMath::Pow(R.Max / R.Min, Alpha) : FMath::Lerp(R.Min, R.Max, Alpha);
	}
}

namespace BlackHolePanelWidgets
{
	const FSlateBrush* PanelBrush()
	{
		static const FSlateRoundedBoxBrush Brush(BackgroundColor, 10.0f, OutlineColor, 1.0f);
		return &Brush;
	}

	TSharedRef<SWidget> MakeTitle(const FString& Title, TFunction<FString()> Subtitle)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(FText::FromString(Title)).Font(PanelFont(TEXT("Light"), 17)).ColorAndOpacity(ValueColor)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 1.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock).Font(PanelFont(TEXT("Mono"), 9)).ColorAndOpacity(LabelColor)
				.Text_Lambda([Subtitle = MoveTemp(Subtitle)] { return FText::FromString(Subtitle()); })
			];
	}

	TSharedRef<SWidget> MakeNote(TFunction<FString()> Text)
	{
		const TSharedRef<STextBlock> Block = SNew(STextBlock).Font(PanelFont(TEXT("Italic"), 8))
			.ColorAndOpacity(LabelColor).AutoWrapText(true);
		Block->SetText(TAttribute<FText>::CreateLambda([Text] { return FText::FromString(Text()); }));
		Block->SetVisibility(TAttribute<EVisibility>::CreateLambda(
			[Text] { return Text().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; }));
		return Block;
	}

	TSharedRef<SWidget> MakeButton(const FString& Label, const FString& ToolTip, FSimpleDelegate OnClicked, FCondition IsActive)
	{
		return SNew(SButton)
			.ButtonStyle(&ButtonStyle())
			.IsFocusable(false)
			.HAlign(HAlign_Center)
			.ContentPadding(FMargin(4.0f, 6.0f))
			.ToolTipText(FText::FromString(ToolTip))
			.OnClicked_Lambda([OnClicked = MoveTemp(OnClicked)] { OnClicked.ExecuteIfBound(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(PanelFont(TEXT("Bold"), 9))
				.ColorAndOpacity_Lambda([IsActive = MoveTemp(IsActive)] { return FSlateColor(IsActive() ? AccentColor : ValueColor); })
			];
	}

	TSharedRef<SWidget> MakeSlider(const FString& Label, FSliderRange Range, FGetter Getter, FSetter Setter, FFormatter Formatter)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)
			[
				MakeRow(MakeLabel(Label), MakeValueText([Getter, Formatter = MoveTemp(Formatter)] { return Formatter(Getter()); }))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SOverlay)
				+ SOverlay::Slot().VAlign(VAlign_Center)
				[
					SNew(SBox).HeightOverride(3.0f)
					[
						SNew(SProgressBar).Style(&TrackStyle()).FillColorAndOpacity(AccentColor).BorderPadding(FVector2D::ZeroVector)
						.Percent_Lambda([Getter, Range] { return TOptional<float>(float(ToAlpha(Range, Getter()))); })
					]
				]
				+ SOverlay::Slot()
				[
					SNew(SSlider).Style(&SliderStyle()).IsFocusable(false).IndentHandle(false)
					.Value_Lambda([Getter, Range] { return float(ToAlpha(Range, Getter())); })
					.OnValueChanged_Lambda([Setter = MoveTemp(Setter), Range](float Alpha) { Setter(FromAlpha(Range, Alpha)); })
				]
			];
	}

	TSharedRef<SWidget> MakeToggle(const FString& Label, FCondition Getter, TFunction<void(bool)> Setter)
	{
		return SNew(SCheckBox)
			.Style(&ToggleStyle())
			.IsFocusable(false)
			.Padding(FMargin(7.0f, 2.0f))
			.IsChecked_Lambda([Getter = MoveTemp(Getter)] { return Getter() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Setter = MoveTemp(Setter)](ECheckBoxState State) { Setter(State == ECheckBoxState::Checked); })
			[
				MakeLabel(Label)
			];
	}

	TSharedRef<SWidget> MakeReadout(const FString& Label, TFunction<FString()> Getter)
	{
		return MakeRow(MakeLabel(Label), MakeValueText(MoveTemp(Getter)));
	}

	TSharedRef<SWidget> MakeSection(const FString& Title, bool bInitiallyOpen, const TSharedRef<SWidget>& Body)
	{
		const TSharedRef<bool> bOpen = MakeShared<bool>(bInitiallyOpen);
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 9.0f, 0.0f, 2.0f)
			[
				SNew(SButton).ButtonStyle(&HeaderStyle()).IsFocusable(false).ContentPadding(FMargin(0.0f, 2.0f))
				.OnClicked_Lambda([bOpen] { *bOpen = !*bOpen; return FReply::Handled(); })
				[
					MakeRow(
						SNew(STextBlock).Text(FText::FromString(Title)).Font(PanelFont(TEXT("Bold"), 8, 120)).ColorAndOpacity(AccentColor),
						SNew(STextBlock).Font(PanelFont(TEXT("Bold"), 10)).ColorAndOpacity(LabelColor)
						.Text_Lambda([bOpen] { return FText::FromString(*bOpen ? TEXT("\u2212") : TEXT("+")); }))
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox)
				.Visibility_Lambda([bOpen] { return *bOpen ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
				[
					Body
				]
			];
	}
}
