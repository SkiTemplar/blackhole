#include "SBlackHolePanel.h"

#include "Blackbody.h"
#include "BlackHoleGameMode.h"
#include "BlackHoleOrbitPawn.h"
#include "BlackHolePresets.h"
#include "BlackHoleSubsystem.h"
#include "Engine/World.h"
#include "GeodesicDiagram.h"
#include "KerrPhysics.h"
#include "Misc/App.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"

using namespace BlackHolePanelWidgets;

namespace
{
	constexpr float PanelWidth = 340.0f;
	constexpr int32 PresetsInFirstRow = 4;
	constexpr double MinPanelDistance = 1.05; // La cámara recorta según su movimiento y el espín.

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

	FFormatter Decimals(int32 Digits, const FString& Unit = FString())
	{
		return [Digits, Unit](double V) { return FString::Printf(TEXT("%.*f%s"), Digits, V, *Unit); };
	}

	FString FormatPercent(double Value)
	{
		return FString::Printf(TEXT("%.0f %%"), 100.0 * Value);
	}

	void AddRow(const TSharedRef<SVerticalBox>& Box, const TSharedRef<SWidget>& Row)
	{
		Box->AddSlot().AutoHeight().Padding(0.0f, 1.0f)[Row];
	}
}

void SBlackHolePanel::Construct(const FArguments& InArgs)
{
	Controller = InArgs._Controller;
	SetVisibility(EVisibility::SelfHitTestInvisible);

	const TSharedRef<SVerticalBox> Content = SNew(SVerticalBox);
	AddRow(Content, MakeTitle(TEXT("Agujero negro"), [this]
	{
		const FBlackHoleParams P = GetParams();
		return FString::Printf(TEXT("%s · a = %.3f · %s Msol"),
			P.Spin == 0.0 ? TEXT("Schwarzschild") : TEXT("Kerr"), P.Spin, *FormatScientific(P.MassSolar));
	}));
	AddRow(Content, BuildPresets());
	AddRow(Content, MakeSection(TEXT("AGUJERO Y DISCO"), true, BuildPhysics()));
	AddRow(Content, MakeSection(TEXT("CÁMARA"), true, BuildCamera()));
	AddRow(Content, MakeSection(TEXT("ACABADO"), true, BuildLook()));
	AddRow(Content, MakeSection(TEXT("GEODÉSICAS EN 3D"), true, BuildDiagram()));
	AddRow(Content, MakeSection(TEXT("MAGNITUDES DERIVADAS"), true, BuildReadouts()));
	AddRow(Content, BuildFooter());

	ChildSlot
	.HAlign(HAlign_Right)
	.VAlign(VAlign_Top)
	.Padding(16.0f)
	[
		SNew(SBox).WidthOverride(PanelWidth)
		[
			SNew(SBorder)
			.BorderImage(PanelBrush())
			.Padding(FMargin(16.0f, 14.0f))
			// Arrastrar sobre el fondo del panel no debe girar la cámara.
			.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
			[
				SNew(SScrollBox).ConsumeMouseWheel(EConsumeMouseWheel::Always).ScrollBarThickness(FVector2D(4.0f, 4.0f))
				+ SScrollBox::Slot().Padding(0.0f, 0.0f, 4.0f, 0.0f)[Content]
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

AGeodesicDiagram* SBlackHolePanel::GetDiagram() const
{
	const ABlackHoleOrbitPawn* Pawn = GetPawn();
	return Pawn ? Pawn->GetDiagram() : nullptr;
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

bool SBlackHolePanel::IsPresetActive(const FBlackHolePreset& Preset) const
{
	const FBlackHoleParams Params = GetParams();
	return Params == BlackHolePresets::Apply(Params, Preset);
}

void SBlackHolePanel::AddParam(const TSharedRef<SVerticalBox>& Box, const FString& Label, FSliderRange Range,
	double FBlackHoleParams::* Field, FFormatter Formatter) const
{
	AddRow(Box, MakeSlider(Label, Range,
		[this, Field] { return GetParams().*Field; },
		[this, Field](double V) { EditParams([Field, V](FBlackHoleParams& P) { P.*Field = V; }); },
		MoveTemp(Formatter)));
}

void SBlackHolePanel::AddToggle(const TSharedRef<SVerticalBox>& Box, const FString& Label, bool FBlackHoleParams::* Field) const
{
	AddRow(Box, MakeToggle(Label,
		[this, Field] { return GetParams().*Field; },
		[this, Field](bool bValue) { EditParams([Field, bValue](FBlackHoleParams& P) { P.*Field = bValue; }); }));
}

TSharedRef<SVerticalBox> SBlackHolePanel::AddIllustrativeGroup(const TSharedRef<SVerticalBox>& Box) const
{
	const TSharedRef<SVerticalBox> Group = SNew(SVerticalBox);
	Group->SetEnabled(TAttribute<bool>::CreateLambda([this] { return !GetParams().bScientific; }));
	Box->AddSlot().AutoHeight()[Group];
	return Group;
}

TSharedRef<SWidget> SBlackHolePanel::BuildPresets() const
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	const TSharedRef<SHorizontalBox> FirstRow = SNew(SHorizontalBox);
	const TSharedRef<SHorizontalBox> SecondRow = SNew(SHorizontalBox);
	Box->AddSlot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)[FirstRow];
	Box->AddSlot().AutoHeight().Padding(0.0f, 4.0f)[SecondRow];

	const TArray<FBlackHolePreset>& Presets = BlackHolePresets::All();
	for (int32 I = 0; I < Presets.Num(); ++I)
	{
		const FBlackHolePreset* Preset = &Presets[I]; // La lista es estática.
		const bool bFirstInRow = I == 0 || I == PresetsInFirstRow;
		(I < PresetsInFirstRow ? FirstRow : SecondRow)->AddSlot().FillWidth(1.0f)
			.Padding(bFirstInRow ? 0.0f : 4.0f, 0.0f, 0.0f, 0.0f)
		[
			MakeButton(Preset->Name, Preset->Note,
				FSimpleDelegate::CreateLambda([this, Preset]
				{
					if (ABlackHoleOrbitPawn* Pawn = GetPawn())
					{
						Pawn->ApplyPreset(*Preset);
					}
				}),
				[this, Preset] { return IsPresetActive(*Preset); })
		];
	}

	AddRow(Box, MakeNote([this]
	{
		const FBlackHolePreset* Active = BlackHolePresets::All().FindByPredicate(
			[this](const FBlackHolePreset& P) { return IsPresetActive(P); });
		return Active ? Active->Note : FString();
	}));
	return Box;
}

TSharedRef<SWidget> SBlackHolePanel::BuildPhysics() const
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddParam(Box, TEXT("Espín a/M (< 0: disco retrógrado)"), { -Kerr::MaxSpin, Kerr::MaxSpin }, &FBlackHoleParams::Spin, Decimals(3));
	AddParam(Box, TEXT("Masa (masas solares)"), { 1.0, 1.0e11, true }, &FBlackHoleParams::MassSolar, &FormatScientific);
	AddParam(Box, TEXT("Cuánto traga (L / L Eddington)"), { FBlackHoleParams::MinEddingtonRatio, 1.0, true }, &FBlackHoleParams::EddingtonRatio, &FormatScientific);
	AddRow(Box, MakeReadout(TEXT("  brillo de su zona más caliente (Sol = 1)"), [this]
	{
		const FBlackHoleParams P = GetParams();
		return FormatScientific(Blackbody::LuminanceInSuns(Kerr::PeakDiskTemperature(P.Spin, P.MassSolar, P.EddingtonRatio)));
	}));
	AddToggle(Box, TEXT("Gas grueso y translúcido, visto en radio"), &FBlackHoleParams::bThickGas);
	const TSharedRef<SVerticalBox> Gas = SNew(SVerticalBox);
	Gas->SetVisibility(TAttribute<EVisibility>::CreateLambda(
		[this] { return GetParams().bThickGas ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; }));
	Box->AddSlot().AutoHeight()[Gas];
	AddParam(Gas, TEXT("Densidad del gas (electrones/cm³)"), { FBlackHoleParams::MinGasDensity, FBlackHoleParams::MaxGasDensity, true },
		&FBlackHoleParams::GasDensity, &FormatScientific);
	AddParam(Gas, TEXT("Temperatura del gas (K)"), { FBlackHoleParams::MinGasTemperature, FBlackHoleParams::MaxGasTemperature, true },
		&FBlackHoleParams::GasTemperature, &FormatScientific);
	AddParam(Gas, TEXT("Grosor del gas"), { 0.1, 1.5 }, &FBlackHoleParams::GasThickness, Decimals(2));
	AddToggle(Gas, TEXT("Como lo vería el EHT"), &FBlackHoleParams::bTelescopeView);
	AddParam(Gas, TEXT("Borrosidad del telescopio"), { 0.5, 15.0, true }, &FBlackHoleParams::BeamWidth, Decimals(1, TEXT(" M")));
	AddParam(Box, TEXT("Radio exterior del disco"), { 10.0, 100.0, true }, &FBlackHoleParams::DiskOuterRadius, Decimals(1, TEXT(" M")));
	AddParam(Box, TEXT("Ritmo del tiempo"), { 0.0, 50.0 }, &FBlackHoleParams::TimeRate, Decimals(1, TEXT(" M/s")));
	AddToggle(Box, TEXT("Disco de acreción"), &FBlackHoleParams::bShowDisk);
	AddToggle(Box, TEXT("Doppler y desplazamiento gravitatorio"), &FBlackHoleParams::bFrequencyShift);
	AddToggle(Box, TEXT("Oscurecimiento de borde"), &FBlackHoleParams::bLimbDarkening);
	AddToggle(Box, TEXT("Cielo de estrellas"), &FBlackHoleParams::bShowSky);
	AddToggle(Box, TEXT("Cielo real, el que se ve desde la Tierra"), &FBlackHoleParams::bRealSky);
	AddParam(Box, TEXT("Girar el cielo (0 = centro galáctico detrás)"), { -180.0, 180.0 }, &FBlackHoleParams::SkyYaw, Decimals(0, TEXT("°")));
	return Box;
}

TSharedRef<SWidget> SBlackHolePanel::BuildCamera() const
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, BuildMotion());
	const auto AddOrbit = [this, &Box](const TCHAR* Label, FSliderRange Range, double (ABlackHoleOrbitPawn::* Get)() const,
		void (ABlackHoleOrbitPawn::* Set)(double), FFormatter Formatter)
	{
		AddRow(Box, MakeSlider(Label, Range,
			[this, Range, Get] { const ABlackHoleOrbitPawn* P = GetPawn(); return P ? (P->*Get)() : Range.Min; },
			[this, Set](double V) { if (ABlackHoleOrbitPawn* P = GetPawn()) { (P->*Set)(V); } },
			MoveTemp(Formatter)));
	};
	AddOrbit(TEXT("Distancia"), { MinPanelDistance, ABlackHoleOrbitPawn::MaxDistance, true },
		&ABlackHoleOrbitPawn::GetDistance, &ABlackHoleOrbitPawn::SetDistance, Decimals(1, TEXT(" M")));
	AddOrbit(TEXT("Inclinación (0 = polo, 90 = canto)"), { 0.0, 180.0 },
		&ABlackHoleOrbitPawn::GetInclination, &ABlackHoleOrbitPawn::SetInclination, Decimals(1, TEXT("°")));
	AddOrbit(TEXT("Campo de visión"), { 5.0, 120.0 },
		&ABlackHoleOrbitPawn::GetFieldOfView, &ABlackHoleOrbitPawn::SetFieldOfView, Decimals(0, TEXT("°")));
	AddParam(Box, TEXT("Exposición"), { -10.0, 10.0 }, &FBlackHoleParams::ExposureEV,
		[](double V) { return FString::Printf(TEXT("%+.1f EV"), V); });
	AddToggle(Box, TEXT("Brillo real: exposición fija"), &FBlackHoleParams::bRealBrightness);
	const TSharedRef<SVerticalBox> Filter = SNew(SVerticalBox);
	Filter->SetVisibility(TAttribute<EVisibility>::CreateLambda(
		[this] { return GetParams().bRealBrightness ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; }));
	Box->AddSlot().AutoHeight()[Filter];
	AddParam(Filter, TEXT("Filtro de luz (10 = para mirar al Sol)"), { 0.0, FBlackHoleParams::MaxFilterDecades },
		&FBlackHoleParams::FilterDecades, [](double V) { return FString::Printf(TEXT("÷ 10^%.1f"), V); });
	return Box;
}

TSharedRef<SWidget> SBlackHolePanel::BuildMotion() const
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	Box->AddSlot().AutoHeight().Padding(0.0f, 4.0f)[Row];
	const auto AddMotion = [this, &Row](const TCHAR* Name, const TCHAR* Note, ECameraMotion Motion)
	{
		Row->AddSlot().FillWidth(1.0f).Padding(Motion == ECameraMotion::Still ? 0.0f : 4.0f, 0.0f, 0.0f, 0.0f)
		[
			MakeButton(Name, Note,
				FSimpleDelegate::CreateLambda([this, Motion] { EditParams([Motion](FBlackHoleParams& P) { P.CameraMotion = Motion; }); }),
				[this, Motion] { return GetParams().CameraMotion == Motion; })
		];
	};
	AddMotion(TEXT("Quieta"), TEXT("Suspendida con motores a distancia fija."), ECameraMotion::Still);
	AddMotion(TEXT("En órbita"), TEXT("Gira en caída libre en el sentido del disco. La inclinación fija el plano de la órbita."), ECameraMotion::Orbit);
	AddMotion(TEXT("En caída"), TEXT("Cae desde el reposo en el infinito y se detiene justo antes del horizonte. Para repetir, aleja la cámara."), ECameraMotion::Fall);

	const TSharedRef<SVerticalBox> Moving = SNew(SVerticalBox);
	Moving->SetVisibility(TAttribute<EVisibility>::CreateLambda(
		[this] { return GetParams().CameraMotion == ECameraMotion::Still ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; }));
	Box->AddSlot().AutoHeight()[Moving];
	AddToggle(Moving, TEXT("Recorrer la trayectoria"), &FBlackHoleParams::bCameraTravels);
	AddRow(Moving, MakeReadout(TEXT("Velocidad"), [this]
	{
		const ABlackHoleOrbitPawn* Pawn = GetPawn();
		return Pawn ? FString::Printf(TEXT("%.3f c"), Pawn->GetLocalSpeed()) : FString();
	}));
	AddRow(Moving, MakeReadout(TEXT("Su reloj, por cada segundo lejos"), [this]
	{
		const ABlackHoleOrbitPawn* Pawn = GetPawn();
		return Pawn ? FString::Printf(TEXT("%.3f s"), Pawn->GetClockRate()) : FString();
	}));
	return Box;
}

TSharedRef<SWidget> SBlackHolePanel::BuildLook() const
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddToggle(Box, TEXT("Modo científico: apaga todo lo de esta sección"), &FBlackHoleParams::bScientific);
	const TSharedRef<SVerticalBox> Group = AddIllustrativeGroup(Box);
	AddParam(Group, TEXT("Turbulencia del disco"), {}, &FBlackHoleParams::Turbulence, &FormatPercent);
	AddParam(Group, TEXT("Detalle fino del disco"), {}, &FBlackHoleParams::DiskDetail, &FormatPercent);
	AddParam(Group, TEXT("Chorros polares"), {}, &FBlackHoleParams::JetStrength, &FormatPercent);
	AddParam(Group, TEXT("Resplandor"), { 0.0, 3.0 }, &FBlackHoleParams::BloomStrength, &FormatPercent);
	AddParam(Group, TEXT("Gradación de color"), {}, &FBlackHoleParams::Grading, &FormatPercent);
	AddParam(Group, TEXT("Grano"), {}, &FBlackHoleParams::Grain, &FormatPercent);
	AddToggle(Group, TEXT("Exposición automática"), &FBlackHoleParams::bAutoExposure);
	return Box;
}

TSharedRef<SWidget> SBlackHolePanel::BuildDiagram() const
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeToggle(TEXT("Ver desde fuera los rayos del observador"),
		[this] { return GetDiagram() != nullptr; },
		[this](bool bEnabled) { if (ABlackHoleOrbitPawn* Pawn = GetPawn()) { Pawn->SetDiagramMode(bEnabled); } }));

	// Los controles del abanico solo ocupan sitio mientras la vista está activa.
	const TSharedRef<SVerticalBox> Fan = SNew(SVerticalBox);
	Fan->SetVisibility(TAttribute<EVisibility>::CreateLambda(
		[this] { return GetDiagram() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; }));
	Box->AddSlot().AutoHeight()[Fan];

	AddRow(Fan, MakeSlider(TEXT("Plano del abanico (0 = horizontal)"), { 0.0, 180.0 },
		[this] { const AGeodesicDiagram* D = GetDiagram(); return D ? D->GetRollDegrees() : 0.0; },
		[this](double V) { if (AGeodesicDiagram* D = GetDiagram()) { D->SetRollDegrees(V); } },
		Decimals(0, TEXT("°"))));
	AddRow(Fan, MakeSlider(TEXT("Rayos"), { double(AGeodesicDiagram::MinRays), double(AGeodesicDiagram::MaxRays) },
		[this] { const AGeodesicDiagram* D = GetDiagram(); return D ? double(D->GetNumRays()) : double(AGeodesicDiagram::MinRays); },
		[this](double V) { if (AGeodesicDiagram* D = GetDiagram()) { D->SetNumRays(FMath::RoundToInt32(V)); } },
		Decimals(0)));

	const auto AddCount = [this, &Fan](const TCHAR* Label, KerrGeodesic::EFate Fate)
	{
		AddRow(Fan, MakeReadout(Label, [this, Fate]
		{
			const AGeodesicDiagram* D = GetDiagram();
			return FString::FromInt(D ? D->CountFate(Fate) : 0);
		}));
	};
	AddCount(TEXT("Rojo: acaban en el horizonte"), KerrGeodesic::EFate::Horizon);
	AddCount(TEXT("Naranja: vienen del disco"), KerrGeodesic::EFate::Disk);
	AddCount(TEXT("Azul: vienen del cielo"), KerrGeodesic::EFate::Sky);
	AddRow(Fan, MakeReadout(TEXT("Verde: órbitas ecuatoriales del fotón"), [] { return FString(); }));
	return Box;
}

TSharedRef<SWidget> SBlackHolePanel::BuildReadouts() const
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	const auto Add = [&Box](const TCHAR* Label, TFunction<FString()> Getter) { AddRow(Box, MakeReadout(Label, MoveTemp(Getter))); };
	const FFormatter InM = Decimals(3, TEXT(" M"));

	Add(TEXT("Horizonte de sucesos"), [this, InM] { return InM(Kerr::HorizonRadius(GetParams().Spin)); });
	Add(TEXT("  en unidades físicas"), [this]
	{
		const FBlackHoleParams P = GetParams();
		return FormatLength(Kerr::HorizonRadius(P.Spin) * Kerr::GravitationalRadiusMeters(P.MassSolar));
	});
	Add(TEXT("Órbita del fotón, a favor del disco"), [this, InM] { return InM(Kerr::PhotonOrbitRadius(GetParams().Spin)); });
	Add(TEXT("Órbita del fotón, en contra"), [this, InM] { return InM(Kerr::PhotonOrbitRadius(-GetParams().Spin)); });
	Add(TEXT("Impacto crítico, a favor"), [this, InM] { return InM(Kerr::CriticalImpactParameter(GetParams().Spin)); });
	Add(TEXT("Impacto crítico, en contra"), [this, InM] { return InM(Kerr::CriticalImpactParameter(-GetParams().Spin)); });
	Add(TEXT("ISCO (borde interior del disco)"), [this, InM] { return InM(Kerr::IscoRadius(GetParams().Spin)); });
	Add(TEXT("Periodo orbital en la ISCO"), [this]
	{
		const FBlackHoleParams P = GetParams();
		const double Period = 2.0 * UE_DOUBLE_PI / Kerr::OrbitalFrequency(Kerr::IscoRadius(P.Spin), P.Spin);
		return FormatDuration(Period * Kerr::GravitationalTimeSeconds(P.MassSolar));
	});
	Add(TEXT("Eficiencia radiativa"), [this]
	{
		return FString::Printf(TEXT("%.2f %%"), 100.0 * Kerr::RadiativeEfficiency(GetParams().Spin));
	});
	Add(TEXT("Temperatura máxima del disco"), [this]
	{
		const FBlackHoleParams P = GetParams();
		const double Peak = Kerr::PeakDiskTemperature(P.Spin, P.MassSolar, P.EddingtonRatio);
		return FString::Printf(TEXT("%.0f K%s"), Peak, Peak < Blackbody::MinVisibleTemperature ? TEXT(" (infrarrojo)") : TEXT(""));
	});
	return Box;
}

TSharedRef<SWidget> SBlackHolePanel::BuildFooter() const
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Box->AddSlot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)
	[
		MakeReadout(TEXT("Fotogramas por segundo · muestras por píxel"), [this]
		{
			const UBlackHoleSubsystem* Subsystem = GetSubsystem();
			return FString::Printf(TEXT("%.0f · %d"), 1.0 / FMath::Max(FApp::GetDeltaTime(), 1e-4),
				Subsystem ? Subsystem->GetAccumulatedSamples() : 0);
		})
	];
	AddRow(Box, MakeNote([] { return FString(TEXT("F científico · G geodésicas · H panel · Espacio pausa · C captura")); }));
	return Box;
}
