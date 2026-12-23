#include "Blackbody.h"
#include "GeodesicFan.h"
#include "KerrGeodesic.h"
#include "KerrPhysics.h"
#include "Misc/AutomationTest.h"

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	KerrGeodesic::FTetrad EquatorialTetrad(double R, double Spin)
	{
		return KerrGeodesic::MakeStaticTetrad(FVector3d(R, 0, 0), FVector3d(-1, 0, 0),
			FVector3d(0, 1, 0), FVector3d(0, 0, 1), -Spin);
	}

	/** Rayo del borde de la sombra en la dirección (Right, Up) del plano de imagen. */
	KerrGeodesic::FState ShadowEdge(double Spin, double Right, double Up)
	{
		const KerrGeodesic::FTetrad Tetrad = EquatorialTetrad(50.0, Spin);
		double Captured = 0.0;
		double Escaped = 0.5;
		const auto RayAt = [&](double Angle)
		{
			return KerrGeodesic::MakeRay(Tetrad,
				FVector3d(FMath::Cos(Angle), Right * FMath::Sin(Angle), Up * FMath::Sin(Angle)));
		};
		for (int32 I = 0; I < 40; ++I)
		{
			const double Middle = 0.5 * (Captured + Escaped);
			KerrGeodesic::FState State = RayAt(Middle);
			const bool bEscapes = KerrGeodesic::Trace(State, -Spin, 0.02, 200.0, 20000) == KerrGeodesic::EOutcome::Escaped;
			(bEscapes ? Escaped : Captured) = Middle;
		}
		return RayAt(Captured);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKerrRadiiTest, "BlackHole.Kerr.Radios", TestFlags)
bool FKerrRadiiTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Horizonte, a = 0"), Kerr::HorizonRadius(0.0), 2.0, 1e-12);
	TestEqual(TEXT("ISCO, a = 0"), Kerr::IscoRadius(0.0), 6.0, 1e-9);
	TestEqual(TEXT("ISCO, a = 0,998"), Kerr::IscoRadius(0.998), 1.2370, 1e-3);
	TestEqual(TEXT("ISCO retrógrada, a = -1"), Kerr::IscoRadius(-1.0), 9.0, 1e-9);
	TestEqual(TEXT("Órbita del fotón, a = 0"), Kerr::PhotonOrbitRadius(0.0), 3.0, 1e-12);
	TestEqual(TEXT("Órbita retrógrada del fotón, a = -1"), Kerr::PhotonOrbitRadius(-1.0), 4.0, 1e-9);
	TestEqual(TEXT("Impacto crítico, a = 0"), Kerr::CriticalImpactParameter(0.0), 3.0 * FMath::Sqrt(3.0), 1e-9);
	TestEqual(TEXT("Impacto crítico retrógrado, a = -1"), Kerr::CriticalImpactParameter(-1.0), 7.0, 1e-9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKerrDiskTest, "BlackHole.Kerr.Disco", TestFlags)
bool FKerrDiskTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Eficiencia, a = 0"), Kerr::RadiativeEfficiency(0.0), 1.0 - FMath::Sqrt(8.0 / 9.0), 1e-9);
	TestEqual(TEXT("Sin flujo en la ISCO"), Kerr::PageThorneFlux(Kerr::IscoRadius(0.5), 0.5), 0.0);

	for (const double A : { -0.9, -0.3, 0.0, 0.5, 0.9, 0.998 })
	{
		// Lejos del agujero el flujo tiende al newtoniano 3 / (8 pi r^3), con correcciones r^(-1/2).
		const double Far = 1.0e8;
		TestEqual(FString::Printf(TEXT("Límite newtoniano, a = %.3f"), A),
			Kerr::PageThorneFlux(Far, A) * Far * Far * Far * 8.0 * UE_DOUBLE_PI / 3.0, 1.0, 1e-3);

		// Conservación: lo radiado hasta el infinito, con su energía, es la eficiencia de la ISCO.
		// dL/dr = 4 pi r F E, donde E = -u_t es la energía específica del gas emisor.
		const double Isco = Kerr::IscoRadius(A);
		constexpr int32 NumSteps = 40000;
		const double LogRange = FMath::Loge(1.0e7 / Isco);
		double Luminosity = 0.0;
		for (int32 I = 0; I < NumSteps; ++I)
		{
			const double R = Isco * FMath::Exp(LogRange * (I + 0.5) / NumSteps);
			Luminosity += 4.0 * UE_DOUBLE_PI * R * R * Kerr::PageThorneFlux(R, A)
				* Kerr::OrbitalEnergy(R, A) * LogRange / NumSteps;
		}
		TestEqual(FString::Printf(TEXT("Luminosidad total, a = %.3f"), A),
			Luminosity / Kerr::RadiativeEfficiency(A), 1.0, 1e-3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKerrInvariantsTest, "BlackHole.Geodesicas.Invariantes", TestFlags)
bool FKerrInvariantsTest::RunTest(const FString& Parameters)
{
	for (const double Spin : { -0.9, 0.0, 0.5, 0.998 })
	{
		const KerrGeodesic::FTetrad Tetrad = KerrGeodesic::MakeStaticTetrad(FVector3d(20, 5, 9),
			FVector3d(-20, -5, -9).GetSafeNormal(), FVector3d(-5, 20, 0).GetSafeNormal(), FVector3d(0, 0, 1), -Spin);
		KerrGeodesic::FState State = KerrGeodesic::MakeRay(Tetrad, FVector3d(1.0, 0.25, 0.22).GetSafeNormal());
		const double Lz = KerrGeodesic::AngularMomentum(State);
		const double Carter = KerrGeodesic::CarterConstant(State, -Spin);
		TestEqual(TEXT("El rayo inicial es nulo"), KerrGeodesic::Hamiltonian(State, -Spin), 0.0, 1e-12);

		// El mismo paso que usa el shader por defecto.
		const KerrGeodesic::EOutcome Outcome = KerrGeodesic::Trace(State, -Spin, 0.08, 1000.0, 600);
		TestTrue(TEXT("El rayo escapa"), Outcome == KerrGeodesic::EOutcome::Escaped);
		TestEqual(TEXT("H se conserva"), KerrGeodesic::Hamiltonian(State, -Spin), 0.0, 1e-4);
		TestEqual(TEXT("Lz se conserva"), KerrGeodesic::AngularMomentum(State) / Lz, 1.0, 1e-3);
		TestEqual(TEXT("La constante de Carter se conserva"), KerrGeodesic::CarterConstant(State, -Spin) / Carter, 1.0, 1e-3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKerrDeflectionTest, "BlackHole.Geodesicas.Deflexion", TestFlags)
bool FKerrDeflectionTest::RunTest(const FString& Parameters)
{
	// Rayo que llega del infinito con parámetro de impacto grande: 4/b + 15 pi / (4 b^2).
	constexpr double B = 200.0;
	constexpr double Start = 1.0e7;
	const KerrGeodesic::FTetrad Tetrad = EquatorialTetrad(Start, 0.0);
	const double Angle = B / Start;
	KerrGeodesic::FState State = KerrGeodesic::MakeRay(Tetrad, FVector3d(FMath::Cos(Angle), FMath::Sin(Angle), 0.0));
	const FVector3d Before = KerrGeodesic::Derivative(State, 0.0).DX.GetSafeNormal();
	KerrGeodesic::Trace(State, 0.0, 0.02, Start, 100000);
	const FVector3d After = KerrGeodesic::Derivative(State, 0.0).DX.GetSafeNormal();
	const double Deflection = FMath::Asin(Before.Cross(After).Length());
	const double Expected = 4.0 / B + 15.0 * UE_DOUBLE_PI / (4.0 * B * B);
	TestEqual(TEXT("Deflexión en campo débil"), Deflection / Expected, 1.0, 1e-3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKerrShadowTest, "BlackHole.Geodesicas.Sombra", TestFlags)
bool FKerrShadowTest::RunTest(const FString& Parameters)
{
	for (const double Spin : { 0.0, 0.5, 0.9 })
	{
		// El momento angular del fotón real es el opuesto al del rayo trazado hacia atrás.
		for (const double Side : { -1.0, 1.0 })
		{
			const double Lambda = -KerrGeodesic::AngularMomentum(ShadowEdge(Spin, Side, 0.0));
			const double Expected = Lambda > 0.0
				? Kerr::CriticalImpactParameter(Spin)
				: Kerr::CriticalImpactParameter(-Spin);
			TestEqual(FString::Printf(TEXT("Borde ecuatorial, a = %.1f, lado %.0f"), Spin, Side),
				FMath::Abs(Lambda), Expected, 1e-4);
		}
	}

	// Fuera del ecuador el borde debe caer sobre la curva de Bardeen (1973).
	constexpr double A = 0.9;
	for (const FVector2D Direction : { FVector2D(0.0, 1.0), FVector2D(0.6, 0.8), FVector2D(-0.6, 0.8) })
	{
		const KerrGeodesic::FState Edge = ShadowEdge(A, Direction.X, Direction.Y);
		const double Lambda = -KerrGeodesic::AngularMomentum(Edge);
		const double Eta = KerrGeodesic::CarterConstant(Edge, -A);
		double Low = Kerr::PhotonOrbitRadius(A);
		double High = Kerr::PhotonOrbitRadius(-A);
		for (int32 I = 0; I < 60; ++I)
		{
			const double R = 0.5 * (Low + High);
			const double LambdaAtR = (R * R * (3.0 - R) - A * A * (R + 1.0)) / (A * (R - 1.0));
			(LambdaAtR > Lambda ? Low : High) = R;
		}
		const double R = 0.5 * (Low + High);
		const double Expected = R * R * R * (4.0 * A * A - R * FMath::Square(R - 3.0)) / FMath::Square(A * (R - 1.0));
		TestEqual(FString::Printf(TEXT("Curva de Bardeen, dirección (%.1f, %.1f)"), Direction.X, Direction.Y),
			Eta / Expected, 1.0, 1e-4);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGeodesicFanTest, "BlackHole.Geodesicas.Abanico", TestFlags)
bool FGeodesicFanTest::RunTest(const FString& Parameters)
{
	using namespace KerrGeodesic;

	// Sin disco ni espín, el rayo cae si y solo si su parámetro de impacto es menor que 3 sqrt(3).
	FFanSettings Settings;
	Settings.NumRays = 101;
	const FObserver Observer;
	const FTetrad Tetrad = EquatorialTetrad(Observer.Position.Length(), 0.0);
	const TArray<FPath> Paths = TraceFan(Observer, Settings);
	TestEqual(TEXT("Número de rayos"), Paths.Num(), Settings.NumRays);
	for (int32 I = 0; I < Paths.Num(); ++I)
	{
		const double Angle = (2.0 * I / (Settings.NumRays - 1) - 1.0) * Settings.HalfAngle;
		const double Impact = FMath::Abs(AngularMomentum(
			MakeRay(Tetrad, FVector3d(FMath::Cos(Angle), FMath::Sin(Angle), 0.0))));
		const EFate Expected = Impact < Kerr::CriticalImpactParameter(0.0) ? EFate::Horizon : EFate::Sky;
		TestTrue(FString::Printf(TEXT("Final del rayo con b = %.3f"), Impact), Paths[I].Fate == Expected);
	}

	// Con espín, la sombra ecuatorial es asimétrica: caen más rayos del lado contrario al giro.
	Settings.Spin = 0.95;
	Settings.Roll = 0.0;
	int32 Prograde = 0;
	int32 Retrograde = 0;
	const TArray<FPath> Spinning = TraceFan(Observer, Settings);
	for (int32 I = 0; I < Spinning.Num(); ++I)
	{
		if (Spinning[I].Fate == EFate::Horizon && I != Spinning.Num() / 2)
		{
			// El rayo trazado hacia +Y lleva L > 0; el fotón real, el opuesto.
			++(I > Spinning.Num() / 2 ? Retrograde : Prograde);
		}
	}
	TestTrue(TEXT("Asimetría de la sombra con espín"), Retrograde > 2 * Prograde && Prograde > 0);

	// Todo rayo que acaba en el disco termina en su plano y entre sus bordes.
	Settings.Roll = UE_DOUBLE_HALF_PI;
	Settings.DiskOuterRadius = 18.0;
	FObserver Tilted;
	Tilted.Position = FVector3d(40.0, 0.0, 10.0);
	Tilted.Forward = -Tilted.Position.GetSafeNormal();
	Tilted.Up = Tilted.Forward.Cross(FVector3d(0.0, -1.0, 0.0));
	int32 DiskHits = 0;
	for (const FPath& Path : TraceFan(Tilted, Settings))
	{
		TestTrue(TEXT("Ningún rayo agota los pasos"), Path.Fate != EFate::StepLimit);
		if (Path.Fate == EFate::Disk)
		{
			++DiskHits;
			const double R = Radius(Path.Points.Last(), -Settings.Spin);
			TestTrue(TEXT("Impacto dentro del disco"), FMath::Abs(Path.Points.Last().Z) < 1e-9
				&& R > Kerr::IscoRadius(Settings.Spin) && R < Settings.DiskOuterRadius);
		}
	}
	TestTrue(TEXT("Algún rayo toca el disco"), DiskHits > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBlackbodyTest, "BlackHole.CuerpoNegro", TestFlags)
bool FBlackbodyTest::RunTest(const FString& Parameters)
{
	const FVector4f White = Blackbody::Evaluate(6504.0);
	TestTrue(TEXT("6504 K es casi blanco"),
		FMath::Abs(White.X - 1.0f) < 0.08f && FMath::Abs(White.Y - 1.0f) < 0.08f && FMath::Abs(White.Z - 1.0f) < 0.08f);
	const FVector4f Warm = Blackbody::Evaluate(3000.0);
	TestTrue(TEXT("3000 K es rojizo"), Warm.X > Warm.Y && Warm.Y > Warm.Z);
	const FVector4f Hot = Blackbody::Evaluate(30000.0);
	TestTrue(TEXT("30 000 K es azulado"), Hot.Z > Hot.Y && Hot.Y > Hot.X);

	for (const double Cold : { 60.0, 222.0, 600.0, 1000.0 })
	{
		const FVector4f Red = Blackbody::Evaluate(Cold);
		TestTrue(FString::Printf(TEXT("%.0f K es rojo"), Cold), Red.X > 3.0f * Red.Y && Red.Y >= Red.Z);
	}

	// Un disco de 222 K (masa y luminosidad extremas del panel) debe caber en la tabla del shader.
	TestTrue(TEXT("El disco más frío cabe en la tabla"),
		Kerr::PeakPolarTemperature(0.0, 1.0e11, 1.0e-8) > Blackbody::MinTemperature);
	TestTrue(TEXT("Luminancia finita en el mínimo"), FMath::IsFinite(Blackbody::Evaluate(Blackbody::MinTemperature).W));

	// En el régimen de Rayleigh-Jeans la luminancia es proporcional a la temperatura.
	const double Slope = (Blackbody::Evaluate(2.0e8).W - Blackbody::Evaluate(1.0e8).W) / FMath::Loge(2.0);
	TestEqual(TEXT("Rayleigh-Jeans"), Slope, 1.0, 1e-3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDiskEmissionTest, "BlackHole.Kerr.Emision", TestFlags)
bool FDiskEmissionTest::RunTest(const FString& Parameters)
{
	// Sin espín, el gas es un observador que se mueve a V respecto al estático: Doppler y aberración.
	constexpr double R = 9.0;
	const double Lapse = FMath::Sqrt(1.0 - 2.0 / R);
	const double V = Kerr::OrbitalFrequency(R, 0.0) * R / Lapse;
	const double Gamma = 1.0 / FMath::Sqrt(1.0 - V * V);
	for (const FVector3d Raw : { FVector3d(1, 0, 1), FVector3d(0.2, 0.9, 0.3), FVector3d(-0.4, -0.8, 0.5), FVector3d(0, 0, -1) })
	{
		const FVector3d N = Raw.GetSafeNormal();
		const KerrGeodesic::FState State = KerrGeodesic::MakeRay(EquatorialTetrad(R, 0.0), N);
		// El fotón real viaja en la dirección -N.
		const double Boost = Gamma * (1.0 + V * N.Y);
		TestEqual(TEXT("Energía en el sistema del gas"), KerrGeodesic::DiskEmittedEnergy(State, 0.0) * Lapse / Boost, 1.0, 1e-9);
		TestEqual(TEXT("Coseno de emisión"), KerrGeodesic::DiskEmissionCosine(State, 0.0), FMath::Abs(N.Z) / Boost, 1e-9);
	}

	// Con espín, contra la constante de Carter: en el ecuador vale p_theta^2.
	for (const double Spin : { -0.9, 0.5, 0.998 })
	{
		const KerrGeodesic::FState State = KerrGeodesic::MakeRay(
			EquatorialTetrad(12.0, Spin), FVector3d(0.5, 0.6, 0.7).GetSafeNormal());
		const double Expected = FMath::Sqrt(KerrGeodesic::CarterConstant(State, -Spin))
			/ (12.0 * KerrGeodesic::DiskEmittedEnergy(State, Spin));
		TestEqual(FString::Printf(TEXT("Coseno frente a Carter, a = %.3f"), Spin),
			KerrGeodesic::DiskEmissionCosine(State, Spin), Expected, 1e-9);
	}

	// El oscurecimiento de borde reparte la luz por ángulos sin cambiar el flujo emitido.
	constexpr int32 NumSteps = 2000;
	double Flux = 0.0;
	for (int32 I = 0; I < NumSteps; ++I)
	{
		const double Mu = (I + 0.5) / NumSteps;
		Flux += 2.0 * Mu * Kerr::LimbDarkening(Mu) / NumSteps;
	}
	TestEqual(TEXT("Flujo conservado"), Flux, 1.0, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJetEmissionTest, "BlackHole.Kerr.Chorros", TestFlags)
bool FJetEmissionTest::RunTest(const FString& Parameters)
{
	using namespace KerrGeodesic;
	constexpr double Spin = 0.9;
	const auto AxisRay = [](double Z, const FVector3d& N)
	{
		return MakeRay(MakeStaticTetrad(FVector3d(0, 0, Z), FVector3d(0, 0, 1), FVector3d(1, 0, 0), FVector3d(0, 1, 0), -Spin), N);
	};

	// Lejos del agujero queda el Doppler de la relatividad especial. El fotón real viaja en la dirección -N.
	const double Gamma = 1.0 / FMath::Sqrt(1.0 - JetSpeed * JetSpeed);
	for (const FVector3d Raw : { FVector3d(1, 0, 0), FVector3d(-1, 0, 0), FVector3d(0.3, 0.8, -0.2) })
	{
		const FVector3d N = Raw.GetSafeNormal();
		TestEqual(TEXT("Chorro de arriba"), JetEmittedEnergy(AxisRay(1.0e7, N), -Spin), Gamma * (1.0 + JetSpeed * N.X), 1e-5);
		TestEqual(TEXT("Chorro de abajo"), JetEmittedEnergy(AxisRay(-1.0e7, N), -Spin), Gamma * (1.0 - JetSpeed * N.X), 1e-5);
	}

	// Cerca del horizonte la velocidad del gas sigue siendo menor que la de la luz.
	const double Near = JetEmittedEnergy(AxisRay(2.2, FVector3d(-1, 0, 0)), -Spin);
	TestTrue(TEXT("Energía finita y positiva junto al agujero"), FMath::IsFinite(Near) && Near > 0.0);
	return true;
}
