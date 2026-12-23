#include "../BlackHoleOrbitPawn.h"
#include "../BlackHolePresets.h"
#include "Blackbody.h"
#include "KerrPhysics.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlackHolePresetsTest, "BlackHole.Preajustes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBlackHolePresetsTest::RunTest(const FString& Parameters)
{
	for (const FBlackHolePreset& Preset : BlackHolePresets::All())
	{
		const FBlackHoleParams& P = Preset.Params;
		TestTrue(Preset.Name + TEXT(": dentro de los límites del panel"), P.Sanitized() == P);
		TestTrue(Preset.Name + TEXT(": distancia alcanzable"),
			Preset.Distance >= ABlackHoleOrbitPawn::MinDistance && Preset.Distance <= ABlackHoleOrbitPawn::MaxDistance);
		TestEqual(Preset.Name + TEXT(": solo el tranquilo no emite luz visible"),
			Kerr::PeakDiskTemperature(P.Spin, P.MassSolar, P.EddingtonRatio) <= Blackbody::MinVisibleTemperature,
			Preset.Id == TEXT("tranquilo"));
		TestTrue(Preset.Name + TEXT(": se encuentra por su identificador"), BlackHolePresets::Find(Preset.Id) == &Preset);
	}
	TestNull(TEXT("Identificador desconocido"), BlackHolePresets::Find(TEXT("gargantua")));

	FBlackHoleParams Current;
	Current.bScientific = true;
	Current.MaxSteps = 900;
	Current.bRealBrightness = true;
	Current.FilterDecades = 7.0;
	const FBlackHoleParams M87 = BlackHolePresets::Apply(Current, *BlackHolePresets::Find(TEXT("M87")));
	TestTrue(TEXT("Un objeto real respeta el modo científico"), M87.bScientific);
	TestEqual(TEXT("La precisión del trazado se conserva"), M87.MaxSteps, 900);
	TestTrue(TEXT("El brillo real se conserva para comparar"), M87.bRealBrightness && M87.FilterDecades == 7.0);
	TestFalse(TEXT("El de cine sale del modo científico"),
		BlackHolePresets::Apply(Current, *BlackHolePresets::Find(TEXT("cine"))).bScientific);
	return true;
}
