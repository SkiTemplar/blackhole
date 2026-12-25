#include "../BlackHoleConsole.h"
#include "../BlackHoleFilm.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlackHoleFilmTest, "BlackHole.Toma",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBlackHoleFilmTest::RunTest(const FString& Parameters)
{
	const TOptional<FBlackHoleFilmTrack> Tilt = FBlackHoleFilmTrack::Parse(TEXT("Inclination=80:-20"));
	if (TestTrue(TEXT("Se lee un intervalo"), Tilt.IsSet()))
	{
		TestEqual(TEXT("El nombre se normaliza"), Tilt->Name, FString(TEXT("inclination")));
		TestEqual(TEXT("Principio"), Tilt->Evaluate(0.0), 80.0);
		TestEqual(TEXT("Mitad"), Tilt->Evaluate(0.5), 30.0);
		TestEqual(TEXT("Final"), Tilt->Evaluate(1.0), -20.0);
	}
	const TOptional<FBlackHoleFilmTrack> Fixed = FBlackHoleFilmTrack::Parse(TEXT("spin=0.9"));
	TestTrue(TEXT("Un valor suelto es constante"), Fixed.IsSet() && Fixed->Evaluate(0.0) == 0.9 && Fixed->Evaluate(1.0) == 0.9);
	TestTrue(TEXT("Lo que no cambia solo se fija al empezar"), Fixed->AppliesAt(0.0) && !Fixed->AppliesAt(0.5) && Tilt->AppliesAt(0.5));
	const TOptional<FBlackHoleFilmTrack> Zoom = FBlackHoleFilmTrack::Parse(TEXT("distance=400:25"));
	TestTrue(TEXT("La distancia avanza en proporción"), Zoom.IsSet() && FMath::IsNearlyEqual(Zoom->Evaluate(0.5), 100.0, 1e-9));

	for (const TCHAR* Bad : { TEXT("spin"), TEXT("=1:2"), TEXT("spin=a:b"), TEXT("spin=1:") })
	{
		TestFalse(FString(TEXT("Se rechaza ")) + Bad, FBlackHoleFilmTrack::Parse(Bad).IsSet());
	}

	FBlackHoleFilm Film;
	Film.Folder = TEXT("C:/tomas");
	Film.NumFrames = 5;
	TestEqual(TEXT("La toma empieza en 0"), Film.AlphaAt(0), 0.0);
	TestEqual(TEXT("La toma acaba en 1"), Film.AlphaAt(4), 1.0);
	TestEqual(TEXT("Fichero numerado"), Film.PathAt(3), FString(TEXT("C:/tomas/00003.png")));

	// Con el ritmo frenando hasta parar, el reloj no retrocede y recorre el área de la rampa.
	Film.NumFrames = 300;
	const FBlackHoleFilmTrack Rate{ TEXT("timerate"), 4.0, 0.0 };
	double Clock = 0.0;
	for (int32 Frame = 1; Frame < Film.NumFrames; ++Frame)
	{
		const double Step = Film.ClockStep(Rate.Evaluate(Film.AlphaAt(Frame - 1)));
		TestTrue(TEXT("El reloj no retrocede"), Step >= 0.0);
		Clock += Step;
	}
	TestEqual(TEXT("Tiempo recorrido"), Clock, 20.0, 1e-9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraOrderTest, "BlackHole.Consola.Orden",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FCameraOrderTest::RunTest(const FString& Parameters)
{
	const auto Order = [](std::initializer_list<const TCHAR*> Names)
	{
		TArray<BlackHoleConsole::FCameraValue> Values;
		for (const TCHAR* Name : Names)
		{
			Values.Emplace(Name, 1.0);
		}
		return FString::JoinBy(BlackHoleConsole::SortCameraValues(Values), TEXT(" "), [](const auto& Value) { return Value.Key; });
	};
	TestEqual(TEXT("La distancia mínima depende de la inclinación"), Order({ TEXT("distance"), TEXT("fov"), TEXT("inclination") }), FString(TEXT("inclination distance fov")));
	TestEqual(TEXT("Si ya van en orden, no cambian"), Order({ TEXT("inclination"), TEXT("distance") }), FString(TEXT("inclination distance")));
	TestEqual(TEXT("Cada cámara conserva lo suyo"), Order({ TEXT("distance"), TEXT("geodesics"), TEXT("inclination") }), FString(TEXT("distance geodesics inclination")));
	return true;
}
