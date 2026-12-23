#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"

/** Piezas del panel con un aspecto común. No conocen la simulación: leen y escriben con funciones. */
namespace BlackHolePanelWidgets
{
	struct FSliderRange
	{
		double Min = 0.0;
		double Max = 1.0;
		bool bLogarithmic = false;
	};

	using FGetter = TFunction<double()>;
	using FSetter = TFunction<void(double)>;
	using FFormatter = TFunction<FString(double)>;
	using FCondition = TFunction<bool()>;

	const struct FSlateBrush* PanelBrush();

	TSharedRef<SWidget> MakeTitle(const FString& Title, TFunction<FString()> Subtitle);
	TSharedRef<SWidget> MakeNote(TFunction<FString()> Text);
	TSharedRef<SWidget> MakeButton(const FString& Label, const FString& ToolTip, FSimpleDelegate OnClicked, FCondition IsActive);
	TSharedRef<SWidget> MakeSlider(const FString& Label, FSliderRange Range, FGetter Getter, FSetter Setter, FFormatter Formatter);
	TSharedRef<SWidget> MakeToggle(const FString& Label, FCondition Getter, TFunction<void(bool)> Setter);
	TSharedRef<SWidget> MakeReadout(const FString& Label, TFunction<FString()> Getter);

	/** Sección que se pliega al pulsar su cabecera. */
	TSharedRef<SWidget> MakeSection(const FString& Title, bool bInitiallyOpen, const TSharedRef<SWidget>& Body);
}
