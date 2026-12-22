#pragma once

#include "BlackHoleParams.h"
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ABlackHoleOrbitPawn;
class ABlackHolePlayerController;
class SVerticalBox;
class UBlackHoleSubsystem;

/** Panel de parámetros en vivo con las magnitudes derivadas. */
class SBlackHolePanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBlackHolePanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ABlackHolePlayerController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	using FGetter = TFunction<double()>;
	using FSetter = TFunction<void(double)>;
	using FFormatter = TFunction<FString(double)>;

	UBlackHoleSubsystem* GetSubsystem() const;
	ABlackHoleOrbitPawn* GetPawn() const;
	FBlackHoleParams GetParams() const;
	void EditParams(TFunctionRef<void(FBlackHoleParams&)> Edit) const;

	void AddHeading(const TSharedRef<SVerticalBox>& Box, const FString& Text) const;
	void AddSlider(const TSharedRef<SVerticalBox>& Box, const FString& Label, double Min, double Max, bool bLogarithmic,
		FGetter Getter, FSetter Setter, FFormatter Formatter) const;
	void AddToggle(const TSharedRef<SVerticalBox>& Box, const FString& Label, bool FBlackHoleParams::* Field) const;
	void AddReadout(const TSharedRef<SVerticalBox>& Box, const FString& Label, TFunction<FString()> Getter) const;

	void BuildControls(const TSharedRef<SVerticalBox>& Box) const;
	void BuildDiagramControls(const TSharedRef<SVerticalBox>& Box) const;
	void BuildReadouts(const TSharedRef<SVerticalBox>& Box) const;

	TWeakObjectPtr<ABlackHolePlayerController> Controller;
};
