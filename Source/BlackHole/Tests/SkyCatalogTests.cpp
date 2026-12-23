#include "Misc/AutomationTest.h"
#include "SkyCatalog.h"

namespace
{
	constexpr EAutomationTestFlags SkyTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FVector3f Galactic(double LongitudeDegrees, double LatitudeDegrees)
	{
		const double L = FMath::DegreesToRadians(LongitudeDegrees);
		const double B = FMath::DegreesToRadians(LatitudeDegrees);
		return FVector3f(FMath::Cos(B) * FMath::Cos(L), FMath::Cos(B) * FMath::Sin(L), FMath::Sin(B));
	}

	bool CellContains(const FSkyGrid& Grid, int32 Cell, const FVector3f& Star)
	{
		for (uint32 I = Grid.Offsets[Cell]; I < Grid.Offsets[Cell + 1]; ++I)
		{
			if (Grid.Stars[I].Direction == Star)
			{
				return true;
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkyStarsTest, "BlackHole.Cielo.Catalogo", SkyTestFlags)
bool FSkyStarsTest::RunTest(const FString& Parameters)
{
	const TArray<FSkyStar> Stars = SkyCatalog::LoadStars();
	if (!TestTrue(TEXT("Catálogo completo"), Stars.Num() > 117000))
	{
		return false;
	}
	// Coordenadas galácticas publicadas; el catálogo va de más a menos brillante.
	const float Cosine = FMath::Cos(FMath::DegreesToRadians(0.05f));
	TestTrue(TEXT("Sirio"), Stars[0].Direction.Dot(Galactic(227.23, -8.89)) > Cosine);
	TestTrue(TEXT("Canopus"), Stars[1].Direction.Dot(Galactic(261.21, -25.29)) > Cosine);
	TestTrue(TEXT("Sirio es más caliente que Arturo"), Stars[0].Temperature > Stars[2].Temperature + 3000.0f);

	const FSkyGrid Grid = SkyCatalog::BuildGrid(Stars);
	TestEqual(TEXT("Una entrada por celda y el final"), Grid.Offsets.Num(), SkyCatalog::NumCells + 1);
	FRandomStream Random(7);
	int32 Missing = 0;
	for (int32 I = 0; I < 20000; ++I)
	{
		// Cualquier dirección a la que llega la luz dibujada de una estrella debe encontrarla en su celda.
		const FVector3f Star = Stars[Random.RandHelper(Stars.Num())].Direction;
		const FVector3f Near = (Star + FVector3f(Random.VRand()) * (0.8f * SkyCatalog::StarRadius)).GetSafeNormal();
		Missing += CellContains(Grid, SkyCatalog::CellIndex(Near), Star) ? 0 : 1;
	}
	TestTrue(FString::Printf(TEXT("Estrellas cortadas en un borde: %d"), Missing), Missing <= 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkyAxesTest, "BlackHole.Cielo.Orientacion", SkyTestFlags)
bool FSkyAxesTest::RunTest(const FString& Parameters)
{
	for (const double Yaw : { -120.0, 0.0, 75.0 })
	{
		const SkyCatalog::FAxes Axes = SkyCatalog::MakeAxes(Yaw);
		TestEqual(TEXT("Ejes unitarios"), Axes.Rotation.Length(), 1.0, 1e-12);
		TestEqual(TEXT("Ejes perpendiculares"), Axes.Center.Dot(Axes.Pole), 0.0, 1e-12);
		TestTrue(TEXT("Sin reflejar el cielo"), FVector3d::CrossProduct(Axes.Center, Axes.Rotation).Equals(Axes.Pole, 1e-12));
	}
	TestTrue(TEXT("Centro galáctico tras el agujero"), SkyCatalog::MakeAxes(0.0).Center.Equals(FVector3d(-1, 0, 0), 1e-12));
	return true;
}
