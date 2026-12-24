#pragma once

#include "BlackHolePanelWidgets.h"
#include "BlackHoleParams.h"
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ABlackHoleOrbitPawn;
class ABlackHolePlayerController;
class AGeodesicDiagram;
class SVerticalBox;
class UBlackHoleSubsystem;
struct FBlackHolePreset;

/** Panel en vivo: preajustes, parámetros por secciones y magnitudes derivadas. */
class SBlackHolePanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBlackHolePanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ABlackHolePlayerController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	UBlackHoleSubsystem* GetSubsystem() const;
	ABlackHoleOrbitPawn* GetPawn() const;
	AGeodesicDiagram* GetDiagram() const;
	FBlackHoleParams GetParams() const;
	void EditParams(TFunctionRef<void(FBlackHoleParams&)> Edit) const;
	bool IsPresetActive(const FBlackHolePreset& Preset) const;

	TSharedRef<SWidget> BuildPresets() const;
	TSharedRef<SWidget> BuildPhysics() const;
	TSharedRef<SWidget> BuildCamera() const;
	TSharedRef<SWidget> BuildMotion() const;
	TSharedRef<SWidget> BuildLook() const;
	TSharedRef<SWidget> BuildDiagram() const;
	TSharedRef<SWidget> BuildReadouts() const;
	TSharedRef<SWidget> BuildFooter() const;

	void AddParam(const TSharedRef<SVerticalBox>& Box, const FString& Label, BlackHolePanelWidgets::FSliderRange Range,
		double FBlackHoleParams::* Field, BlackHolePanelWidgets::FFormatter Formatter) const;
	void AddToggle(const TSharedRef<SVerticalBox>& Box, const FString& Label, bool FBlackHoleParams::* Field) const;

	/** Agrupa lo ilustrativo: se atenúa y no responde en modo científico. */
	TSharedRef<SVerticalBox> AddIllustrativeGroup(const TSharedRef<SVerticalBox>& Box) const;

	TWeakObjectPtr<ABlackHolePlayerController> Controller;
};
