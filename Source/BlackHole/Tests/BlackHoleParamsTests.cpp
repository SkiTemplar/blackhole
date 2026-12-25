#include "../BlackHoleLook.h"
#include "Blackbody.h"
#include "BlackHoleParams.h"
#include "Engine/Scene.h"
#include "Misc/AutomationTest.h"

namespace
{
	constexpr EAutomationTestFlags LookTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScientificModeTest, "BlackHole.Acabado.ModoCientifico", LookTestFlags)
bool FScientificModeTest::RunTest(const FString& Parameters)
{
	FBlackHoleParams Params;
	Params.Spin = 0.7;
	Params.JetStrength = 0.5;
	Params.ExposureEV = 1.5;
	TestTrue(TEXT("Apagado, no cambia nada"), Params.Effective() == Params);

	Params.bScientific = true;
	const FBlackHoleParams Shown = Params.Effective();
	TestEqual(TEXT("Sin turbulencia"), Shown.Turbulence, 0.0);
	TestEqual(TEXT("Sin detalle fino"), Shown.DiskDetail, 0.0);
	TestEqual(TEXT("Sin resplandor"), Shown.BloomStrength, 0.0);
	TestEqual(TEXT("Sin gradación"), Shown.Grading, 0.0);
	TestEqual(TEXT("Sin grano"), Shown.Grain, 0.0);
	TestEqual(TEXT("Sin chorros"), Shown.JetStrength, 0.0);
	TestFalse(TEXT("Exposición fija"), Shown.bAutoExposure);
	TestTrue(TEXT("El oscurecimiento de borde es físico y se conserva"), Shown.bLimbDarkening);
	TestEqual(TEXT("La física se conserva"), Shown.Spin, 0.7);
	TestEqual(TEXT("La exposición manual se conserva"), Shown.ExposureEV, 1.5);
	TestTrue(TEXT("Los valores elegidos no se pierden"), Params.Grading > 0.0);

	FBlackHoleParams Silhouette;
	Silhouette.bSilhouette = true;
	TestEqual(TEXT("La silueta tampoco lleva resplandor"), Silhouette.Effective().BloomStrength, 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTraceKeyTest, "BlackHole.Acabado.Acumulacion", LookTestFlags)
bool FTraceKeyTest::RunTest(const FString& Parameters)
{
	const FBlackHoleParams Base;
	FBlackHoleParams Look = Base;
	Look.Grading = 0.1;
	Look.Grain = 0.9;
	Look.BloomStrength = 2.0;
	Look.ExposureEV = -3.0;
	Look.bAutoExposure = false;
	TestTrue(TEXT("El acabado no reinicia la acumulación"), Look.TraceKey() == Base.TraceKey());

	FBlackHoleParams Physics = Base;
	Physics.Spin = 0.5;
	TestFalse(TEXT("La física sí la reinicia"), Physics.TraceKey() == Base.TraceKey());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLookSettingsTest, "BlackHole.Acabado.Camara", LookTestFlags)
bool FLookSettingsTest::RunTest(const FString& Parameters)
{
	FBlackHoleParams Params;
	Params.ExposureEV = 2.0;
	FPostProcessSettings Settings;
	ApplyBlackHoleLook(Settings, Params, false);
	TestTrue(TEXT("Exposición automática"), Settings.AutoExposureMethod == AEM_Histogram);
	TestEqual(TEXT("El deslizador compensa la exposición"), Settings.AutoExposureBias, 2.0f);

	ApplyBlackHoleLook(Settings, Params, true);
	TestTrue(TEXT("La vista de geodésicas usa exposición fija"), Settings.AutoExposureMethod == AEM_Manual);
	TestEqual(TEXT("y sin compensación"), Settings.AutoExposureBias, 0.0f);

	Params.bScientific = true;
	ApplyBlackHoleLook(Settings, Params.Effective(), false);
	TestTrue(TEXT("El modo científico usa exposición fija"), Settings.AutoExposureMethod == AEM_Manual);
	TestEqual(TEXT("y sin resplandor"), Settings.BloomIntensity, 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFilmParamsTest, "BlackHole.Acabado.Toma", LookTestFlags)
bool FFilmParamsTest::RunTest(const FString& Parameters)
{
	// La exposición automática depende de los fotogramas anteriores: dos tomas iguales saldrían distintas.
	FBlackHoleParams Params;
	Params.ExposureEV = 1.5;
	TestTrue(TEXT("Fuera de la toma es automática"), Params.Effective().bAutoExposure);
	FPostProcessSettings Settings;
	ApplyBlackHoleLook(Settings, Params.ForFilm(), false);
	TestTrue(TEXT("Exposición fija"), Settings.AutoExposureMethod == AEM_Manual);
	TestEqual(TEXT("La exposición manual se conserva"), Settings.AutoExposureBias, 1.5f);
	TestEqual(TEXT("El tiempo se detiene en cada fotograma"), Params.ForFilm().TimeRate, 0.0);
	TestEqual(TEXT("El acabado se conserva"), Params.ForFilm().BloomStrength, Params.BloomStrength);
	Params.bScientific = true;
	TestEqual(TEXT("El modo científico también vale"), Params.ForFilm().BloomStrength, 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRealBrightnessTest, "BlackHole.Acabado.BrilloReal", LookTestFlags)
bool FRealBrightnessTest::RunTest(const FString& Parameters)
{
	FBlackHoleParams Params;
	Params.bRealBrightness = true;
	TestFalse(TEXT("El brillo real fija la exposición"), Params.Effective().bAutoExposure);
	TestTrue(TEXT("sin perder la elección"), Params.bAutoExposure);

	TestEqual(TEXT("El Sol brilla como el Sol"), Blackbody::LuminanceInSuns(Blackbody::SunTemperature), 1.0, 1e-6);
	// Integral de Planck con la curva fotópica, calculada aparte.
	TestEqual(TEXT("Disco inicial, 7640 K"), Blackbody::LuminanceInSuns(7640.0), 3.07, 0.05);
	TestTrue(TEXT("764 K apenas se ve"), Blackbody::LuminanceInSuns(764.0) < 1.0e-11);

	TestEqual(TEXT("Disco opaco de partida"), FBlackHoleParams().DiskOpacity(), 1.0);
	Params.EddingtonRatio = FBlackHoleParams::MinEddingtonRatio;
	TestEqual(TEXT("Sin gas, transparente"), Params.DiskOpacity(), 0.0);
	Params.bScientific = true;
	TestEqual(TEXT("El modo científico mantiene el disco opaco"), Params.DiskOpacity(), 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAnimatedTest, "BlackHole.Acabado.Animacion", LookTestFlags)
bool FAnimatedTest::RunTest(const FString& Parameters)
{
	FBlackHoleParams Params;
	TestTrue(TEXT("El disco inicial gira"), Params.Effective().IsAnimated());
	Params.EddingtonRatio = FBlackHoleParams::MinEddingtonRatio;
	TestFalse(TEXT("Un disco transparente no se ve girar"), Params.Effective().IsAnimated());
	Params.JetStrength = 0.5;
	TestTrue(TEXT("Los chorros sí"), Params.Effective().IsAnimated());

	FBlackHoleParams Gas;
	Gas.bThickGas = true;
	TestTrue(TEXT("Gas con grumos"), Gas.Effective().IsAnimated());
	Gas.Turbulence = 0.0;
	TestFalse(TEXT("Los filamentos no son del gas"), Gas.Effective().IsAnimated());
	TestFalse(TEXT("Con el tiempo parado, nada"), FBlackHoleParams().ForFilm().IsAnimated());

	// El modo científico hace opaco el disco: aunque no cambie nada más, hay que empezar a acumular de cero.
	FBlackHoleParams Faint;
	Faint.EddingtonRatio = FBlackHoleParams::MinEddingtonRatio;
	Faint.Turbulence = Faint.DiskDetail = 0.0;
	FBlackHoleParams Scientific = Faint;
	Scientific.bScientific = true;
	TestTrue(TEXT("Otra opacidad, otra imagen"), Faint.Effective().TraceKey() != Scientific.Effective().TraceKey());
	return true;
}
