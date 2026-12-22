#include "Misc/AutomationTest.h"

// Test de humo: comprueba que el modulo compila y que Tools/test.ps1 ejecuta al menos un test.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlackHoleSmokeTest, "BlackHole.Smoke",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBlackHoleSmokeTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("El modulo carga y el test corre"), true);
	return true;
}
