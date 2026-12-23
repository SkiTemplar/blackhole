#include "../BlackHoleLook.h"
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
	Params.ExposureEV = 1.5;
	TestTrue(TEXT("Apagado, no cambia nada"), Params.Effective() == Params);

	Params.bScientific = true;
	const FBlackHoleParams Shown = Params.Effective();
	TestEqual(TEXT("Sin turbulencia"), Shown.Turbulence, 0.0);
	TestEqual(TEXT("Sin detalle fino"), Shown.DiskDetail, 0.0);
	TestEqual(TEXT("Sin resplandor"), Shown.BloomStrength, 0.0);
	TestEqual(TEXT("Sin gradación"), Shown.Grading, 0.0);
	TestEqual(TEXT("Sin grano"), Shown.Grain, 0.0);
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
