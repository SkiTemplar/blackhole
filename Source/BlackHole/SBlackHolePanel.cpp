#include "SBlackHolePanel.h"

#include "Blackbody.h"
#include "BlackHoleGameMode.h"
#include "BlackHoleOrbitPawn.h"
#include "BlackHoleSubsystem.h"
#include "Engine/World.h"
#include "GeodesicDiagram.h"
#include "KerrPhysics.h"
#include "Misc/App.h"
#include "Brushes/SlateColorBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor LabelColor(0.62f, 0.66f, 0.72f);
	const FLinearColor ValueColor(0.95f, 0.95f, 0.95f);
	const FLinearColor HeadingColor(1.0f, 0.62f, 0.25f);
	const FLinearColor TrackColor(0.30f, 0.33f, 0.38f);
	const FLinearColor BackgroundColor(0.008f, 0.01f, 0.014f, 0.86f);

	FSlateFontInfo PanelFont(const TCHAR* Style, int32 Size)
	{
		return FCoreStyle::GetDefaultFontStyle(Style, Size);
	}

	const FSliderStyle& PanelSliderStyle()
	{
		static const FSliderStyle Style = FSliderStyle(FCoreStyle::Get().GetWidgetStyle<FSliderStyle>("Slider"))
			.SetNormalBarImage(FSlateColorBrush(TrackColor))
			.SetHoveredBarImage(FSlateColorBrush(TrackColor));
		return Style;
	}

	FString FormatScientific(double Value)
	{
		const int32 Exponent = FMath::FloorToInt32(FMath::LogX(10.0, Value) + 1e-9);
		return FString::Printf(TEXT("%.2fe%d"), Value / FMath::Pow(10.0, double(Exponent)), Exponent);
	}

	FString FormatLength(double Meters)
	{
		constexpr double AstronomicalUnit = 1.495978707e11;
		return Meters < 0.1 * AstronomicalUnit
			? FString::Printf(TEXT("%s km"), Meters < 1.0e9 ? *FString::Printf(TEXT("%.1f"), Meters / 1000.0) : *FormatScientific(Meters / 1000.0))
			: FString::Printf(TEXT("%.1f UA"), Meters / AstronomicalUnit);
	}

	FString FormatDuration(double Seconds)
	{
		if (Seconds < 1.0) { return FString::Printf(TEXT("%.2f ms"), Seconds * 1000.0); }
		if (Seconds < 120.0) { return FString::Printf(TEXT("%.1f s"), Seconds); }
		if (Seconds < 7200.0) { return FString::Printf(TEXT("%.1f min"), Seconds / 60.0); }
		if (Seconds < 172800.0) { return FString::Printf(TEXT("%.1f h"), Seconds / 3600.0); }
		return FString::Printf(TEXT("%.1f días"), Seconds / 86400.0);
	}
}

void SBlackHolePanel::Construct(const FArguments& InArgs)
{
	Controller = InArgs._Controller;
	SetVisibility(EVisibility::SelfHitTestInvisible);

	const TSharedRef<SVerticalBox> Content = SNew(SVerticalBox);
	BuildControls(Content);
	BuildDiagramControls(Content);
	BuildReadouts(Content);

	ChildSlot
	.HAlign(HAlign_Right)
	.VAlign(VAlign_Top)
	.Padding(16.0f)
	[
		SNew(SBox).WidthOverride(330.0f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(BackgroundColor)
			.Padding(14.0f)
			// Arrastrar sobre el fondo del panel no debe girar la cámara.
			.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
			[
				SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always)
				+ SScrollBox::Slot()[Content]
			]
		]
	];
}

UBlackHoleSubsystem* SBlackHolePanel::GetSubsystem() const
{
	const UWorld* World = Controller.IsValid() ? Controller->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UBlackHoleSubsystem>() : nullptr;
}

ABlackHoleOrbitPawn* SBlackHolePanel::GetPawn() const
{
	return Controller.IsValid() ? Cast<ABlackHoleOrbitPawn>(Controller->GetPawn()) : nullptr;
}

FBlackHoleParams SBlackHolePanel::GetParams() const
{
	const UBlackHoleSubsystem* Subsystem = GetSubsystem();
	return Subsystem ? Subsystem->GetParams() : FBlackHoleParams();
}

void SBlackHolePanel::EditParams(TFunctionRef<void(FBlackHoleParams&)> Edit) const
{
	if (UBlackHoleSubsystem* Subsystem = GetSubsystem())
	{
		FBlackHoleParams Params = Subsystem->GetParams();
		Edit(Params);
		Subsystem->SetParams(Params);
	}
}

void SBlackHolePanel::AddHeading(const TSharedRef<SVerticalBox>& Box, const FString& Text) const
{
	Box->AddSlot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 3.0f)
	[
		SNew(STextBlock).Text(FText::FromString(Text)).Font(PanelFont(TEXT("Bold"), 10)).ColorAndOpacity(HeadingColor)
	];
}

void SBlackHolePanel::AddSlider(const TSharedRef<SVerticalBox>& Box, const FString& Label, double Min, double Max,
	bool bLogarithmic, FGetter Getter, FSetter Setter, FFormatter Formatter) const
{
	const auto ToSlider = [=](double Value) -> float
	{
		return float(bLogarithmic ? FMath::Loge(Value / Min) / FMath::Loge(Max / Min) : (Value - Min) / (Max - Min));
	};
	const auto FromSlider = [=](float Alpha) -> double
	{
		return bLogarithmic ? Min * FMath::Pow(Max / Min, double(Alpha)) : FMath::Lerp(Min, Max, double(Alpha));
	};

	Box->AddSlot().AutoHeight().Padding(0.0f, 2.0f)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(PanelFont(TEXT("Regular"), 9)).ColorAndOpacity(LabelColor)
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock).Font(PanelFont(TEXT("Regular"), 9)).ColorAndOpacity(ValueColor)
				.Text_Lambda([Getter, Formatter] { return FText::FromString(Formatter(Getter())); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SSlider)
			.Style(&PanelSliderStyle())
			.IsFocusable(false)
			.Value_Lambda([Getter, ToSlider] { return ToSlider(Getter()); })
			.OnValueChanged_Lambda([Setter, FromSlider](float Alpha) { Setter(FromSlider(Alpha)); })
		]
	];
}

void SBlackHolePanel::AddToggle(const TSharedRef<SVerticalBox>& Box, const FString& Label, bool FBlackHoleParams::* Field) const
{
	Box->AddSlot().AutoHeight().Padding(0.0f, 2.0f)
	[
		SNew(SCheckBox)
		.IsFocusable(false)
		.IsChecked_Lambda([this, Field] { return GetParams().*Field ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
		.OnCheckStateChanged_Lambda([this, Field](ECheckBoxState State)
		{
			EditParams([Field, State](FBlackHoleParams& P) { P.*Field = State == ECheckBoxState::Checked; });
		})
		[
			SNew(STextBlock).Text(FText::FromString(Label)).Font(PanelFont(TEXT("Regular"), 9)).ColorAndOpacity(LabelColor)
		]
	];
}

void SBlackHolePanel::AddReadout(const TSharedRef<SVerticalBox>& Box, const FString& Label, TFunction<FString()> Getter) const
{
	Box->AddSlot().AutoHeight().Padding(0.0f, 1.0f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f)
		[
			SNew(STextBlock).Text(FText::FromString(Label)).Font(PanelFont(TEXT("Regular"), 9)).ColorAndOpacity(LabelColor)
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(STextBlock).Font(PanelFont(TEXT("Regular"), 9)).ColorAndOpacity(ValueColor)
			.Text_Lambda([Getter] { return FText::FromString(Getter()); })
		]
	];
}

void SBlackHolePanel::BuildControls(const TSharedRef<SVerticalBox>& Box) const
{
	const auto AddParam = [this, &Box](const TCHAR* Label, double Min, double Max, bool bLog,
		double FBlackHoleParams::* Field, FFormatter Formatter)
	{
		AddSlider(Box, Label, Min, Max, bLog,
			[this, Field] { return GetParams().*Field; },
			[this, Field](double V) { EditParams([Field, V](FBlackHoleParams& P) { P.*Field = V; }); },
			MoveTemp(Formatter));
	};

	AddHeading(Box, TEXT("AGUJERO NEGRO DE KERR"));
	AddParam(TEXT("Espín a/M (< 0: disco retrógrado)"), -Kerr::MaxSpin, Kerr::MaxSpin, false, &FBlackHoleParams::Spin,
		[](double V) { return FString::Printf(TEXT("%.3f"), V); });
	AddParam(TEXT("Masa (masas solares)"), 1.0, 1.0e11, true, &FBlackHoleParams::MassSolar, &FormatScientific);

	AddHeading(Box, TEXT("DISCO DE ACRECIÓN"));
	AddParam(TEXT("Luminosidad (L / L Eddington)"), 1.0e-8, 1.0, true, &FBlackHoleParams::EddingtonRatio, &FormatScientific);
	AddParam(TEXT("Radio exterior"), 10.0, 100.0, true, &FBlackHoleParams::DiskOuterRadius,
		[](double V) { return FString::Printf(TEXT("%.1f M"), V); });
	AddParam(TEXT("Turbulencia (ilustrativa)"), 0.0, 1.0, false, &FBlackHoleParams::Turbulence,
		[](double V) { return FString::Printf(TEXT("%.2f"), V); });
	AddParam(TEXT("Detalle fino (ilustrativo)"), 0.0, 1.0, false, &FBlackHoleParams::DiskDetail,
		[](double V) { return FString::Printf(TEXT("%.2f"), V); });
	AddParam(TEXT("Ritmo del tiempo"), 0.0, 50.0, false, &FBlackHoleParams::TimeRate,
		[](double V) { return FString::Printf(TEXT("%.1f M/s"), V); });
	AddToggle(Box, TEXT("Mostrar disco"), &FBlackHoleParams::bShowDisk);
	AddToggle(Box, TEXT("Doppler y desplazamiento gravitatorio"), &FBlackHoleParams::bFrequencyShift);
	AddToggle(Box, TEXT("Oscurecimiento de borde"), &FBlackHoleParams::bLimbDarkening);
	AddToggle(Box, TEXT("Mostrar cielo"), &FBlackHoleParams::bShowSky);

	AddHeading(Box, TEXT("CÁMARA"));
	AddSlider(Box, TEXT("Distancia"), ABlackHoleOrbitPawn::MinDistance, ABlackHoleOrbitPawn::MaxDistance, true,
		[this] { const ABlackHoleOrbitPawn* P = GetPawn(); return P ? P->GetDistance() : ABlackHoleOrbitPawn::MinDistance; },
		[this](double V) { if (ABlackHoleOrbitPawn* P = GetPawn()) { P->SetDistance(V); } },
		[](double V) { return FString::Printf(TEXT("%.1f M"), V); });
	AddSlider(Box, TEXT("Inclinación (0 = polo, 90 = canto)"), 0.0, 180.0, false,
		[this] { const ABlackHoleOrbitPawn* P = GetPawn(); return P ? P->GetInclination() : 0.0; },
		[this](double V) { if (ABlackHoleOrbitPawn* P = GetPawn()) { P->SetInclination(V); } },
		[](double V) { return FString::Printf(TEXT("%.1f°"), V); });
	AddSlider(Box, TEXT("Campo de visión"), 5.0, 120.0, false,
		[this] { const ABlackHoleOrbitPawn* P = GetPawn(); return P ? P->GetFieldOfView() : 50.0; },
		[this](double V) { if (ABlackHoleOrbitPawn* P = GetPawn()) { P->SetFieldOfView(V); } },
		[](double V) { return FString::Printf(TEXT("%.0f°"), V); });
	AddParam(TEXT("Exposición"), -10.0, 10.0, false, &FBlackHoleParams::ExposureEV,
		[](double V) { return FString::Printf(TEXT("%+.1f EV"), V); });

	const auto Percent = [](double V) { return FString::Printf(TEXT("%.0f %%"), 100.0 * V); };
	AddHeading(Box, TEXT("ACABADO (ILUSTRATIVO)"));
	AddToggle(Box, TEXT("Modo científico: apaga todo lo ilustrativo"), &FBlackHoleParams::bScientific);
	AddToggle(Box, TEXT("Exposición automática"), &FBlackHoleParams::bAutoExposure);
	AddParam(TEXT("Resplandor"), 0.0, 3.0, false, &FBlackHoleParams::BloomStrength, Percent);
	AddParam(TEXT("Gradación de color"), 0.0, 1.0, false, &FBlackHoleParams::Grading, Percent);
	AddParam(TEXT("Grano"), 0.0, 1.0, false, &FBlackHoleParams::Grain, Percent);
}

void SBlackHolePanel::BuildDiagramControls(const TSharedRef<SVerticalBox>& Box) const
{
	const auto GetDiagram = [this]() -> AGeodesicDiagram*
	{
		const ABlackHoleOrbitPawn* Pawn = GetPawn();
		return Pawn ? Pawn->GetDiagram() : nullptr;
	};

	AddHeading(Box, TEXT("GEODÉSICAS EN 3D"));
	Box->AddSlot().AutoHeight().Padding(0.0f, 2.0f)
	[
		SNew(SCheckBox)
		.IsFocusable(false)
		.IsChecked_Lambda([GetDiagram] { return GetDiagram() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
		.OnCheckStateChanged_Lambda([this](ECheckBoxState State)
		{
			if (ABlackHoleOrbitPawn* Pawn = GetPawn())
			{
				Pawn->SetDiagramMode(State == ECheckBoxState::Checked);
			}
		})
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("Ver desde fuera los rayos del observador")))
			.Font(PanelFont(TEXT("Regular"), 9)).ColorAndOpacity(LabelColor)
		]
	];

	// Los controles del abanico solo ocupan sitio mientras la vista está activa.
	const TSharedRef<SVerticalBox> Fan = SNew(SVerticalBox);
	Fan->SetVisibility(TAttribute<EVisibility>::CreateLambda(
		[GetDiagram] { return GetDiagram() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; }));
	Box->AddSlot().AutoHeight()[Fan];

	AddSlider(Fan, TEXT("Plano del abanico (0 = horizontal)"), 0.0, 180.0, false,
		[GetDiagram] { const AGeodesicDiagram* D = GetDiagram(); return D ? D->GetRollDegrees() : 0.0; },
		[GetDiagram](double V) { if (AGeodesicDiagram* D = GetDiagram()) { D->SetRollDegrees(V); } },
		[](double V) { return FString::Printf(TEXT("%.0f°"), V); });
	AddSlider(Fan, TEXT("Rayos"), AGeodesicDiagram::MinRays, AGeodesicDiagram::MaxRays, false,
		[GetDiagram] { const AGeodesicDiagram* D = GetDiagram(); return D ? double(D->GetNumRays()) : AGeodesicDiagram::MinRays; },
		[GetDiagram](double V) { if (AGeodesicDiagram* D = GetDiagram()) { D->SetNumRays(FMath::RoundToInt32(V)); } },
		[](double V) { return FString::Printf(TEXT("%.0f"), V); });

	const auto AddCount = [this, &Fan, GetDiagram](const TCHAR* Label, KerrGeodesic::EFate Fate)
	{
		AddReadout(Fan, Label, [GetDiagram, Fate]
		{
			const AGeodesicDiagram* D = GetDiagram();
			return FString::FromInt(D ? D->CountFate(Fate) : 0);
		});
	};
	AddCount(TEXT("Rojo: acaban en el horizonte"), KerrGeodesic::EFate::Horizon);
	AddCount(TEXT("Naranja: vienen del disco"), KerrGeodesic::EFate::Disk);
	AddCount(TEXT("Azul: vienen del cielo"), KerrGeodesic::EFate::Sky);
	AddReadout(Fan, TEXT("Verde: órbitas ecuatoriales del fotón"), [] { return FString(); });
}

void SBlackHolePanel::BuildReadouts(const TSharedRef<SVerticalBox>& Box) const
{
	const auto InM = [](double V) { return FString::Printf(TEXT("%.3f M"), V); };

	AddHeading(Box, TEXT("MAGNITUDES DERIVADAS"));
	AddReadout(Box, TEXT("Horizonte de sucesos"), [this, InM] { return InM(Kerr::HorizonRadius(GetParams().Spin)); });
	AddReadout(Box, TEXT("  en unidades físicas"), [this]
	{
		const FBlackHoleParams P = GetParams();
		return FormatLength(Kerr::HorizonRadius(P.Spin) * Kerr::GravitationalRadiusMeters(P.MassSolar));
	});
	AddReadout(Box, TEXT("Órbita del fotón, a favor del disco"), [this, InM] { return InM(Kerr::PhotonOrbitRadius(GetParams().Spin)); });
	AddReadout(Box, TEXT("Órbita del fotón, en contra"), [this, InM] { return InM(Kerr::PhotonOrbitRadius(-GetParams().Spin)); });
	AddReadout(Box, TEXT("Impacto crítico, a favor"), [this, InM] { return InM(Kerr::CriticalImpactParameter(GetParams().Spin)); });
	AddReadout(Box, TEXT("Impacto crítico, en contra"), [this, InM] { return InM(Kerr::CriticalImpactParameter(-GetParams().Spin)); });
	AddReadout(Box, TEXT("ISCO (borde interior del disco)"), [this, InM] { return InM(Kerr::IscoRadius(GetParams().Spin)); });
	AddReadout(Box, TEXT("Periodo orbital en la ISCO"), [this]
	{
		const FBlackHoleParams P = GetParams();
		const double Period = 2.0 * UE_DOUBLE_PI / Kerr::OrbitalFrequency(Kerr::IscoRadius(P.Spin), P.Spin);
		return FormatDuration(Period * Kerr::GravitationalTimeSeconds(P.MassSolar));
	});
	AddReadout(Box, TEXT("Eficiencia radiativa"), [this]
	{
		return FString::Printf(TEXT("%.2f %%"), 100.0 * Kerr::RadiativeEfficiency(GetParams().Spin));
	});
	AddReadout(Box, TEXT("Temperatura máxima del disco"), [this]
	{
		const FBlackHoleParams P = GetParams();
		const double Peak = Kerr::PeakDiskTemperature(P.Spin, P.MassSolar, P.EddingtonRatio);
		return FString::Printf(TEXT("%.0f K%s"), Peak, Peak < Blackbody::MinVisibleTemperature ? TEXT(" (infrarrojo)") : TEXT(""));
	});

	AddHeading(Box, TEXT("RENDER"));
	AddReadout(Box, TEXT("Muestras por píxel"), [this]
	{
		const UBlackHoleSubsystem* Subsystem = GetSubsystem();
		return FString::FromInt(Subsystem ? Subsystem->GetAccumulatedSamples() : 0);
	});
	AddReadout(Box, TEXT("Fotogramas por segundo"), []
	{
		return FString::Printf(TEXT("%.0f"), 1.0 / FMath::Max(FApp::GetDeltaTime(), 1e-4));
	});
	AddReadout(Box, TEXT("G geodésicas · H panel · Espacio pausa · C captura"), [] { return FString(); });
}
