#include "CameraMotion.h"
#include "GeodesicFan.h"
#include "KerrGeodesic.h"
#include "KerrPhysics.h"
#include "Misc/AutomationTest.h"

using namespace CameraMotion;

namespace
{
	constexpr EAutomationTestFlags MotionTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	const FPhase Equator{ UE_DOUBLE_HALF_PI, 0.0 };

	/** Tétrada con los ejes en (r, theta, phi) y la cámara en phi = 0. */
	KerrGeodesic::FTetrad MakeLocalTetrad(ECameraMotion Motion, double R, const FPhase& Phase, double Spin)
	{
		const double S = FMath::Sin(Phase.Theta());
		const double C = FMath::Cos(Phase.Theta());
		return MakeTetrad(Motion, Phase, FVector3d(S, 0, C) * R, FVector3d(S, 0, C), FVector3d(C, 0, -S), FVector3d(0, 1, 0), Spin);
	}

	/** Energía que mide la cámara para el fotón con E = 1 que ve en la dirección N. */
	double SeenEnergy(const KerrGeodesic::FTetrad& T, const FVector3d& N)
	{
		return -1.0 / (T.Time.X + T.Forward.X * N.X + T.Right.X * N.Y + T.Up.X * N.Z);
	}

	/** Producto g^{mu nu} U_mu V_nu en Kerr-Schild, con U y V covariantes (t, x, y, z). */
	double InverseDot(const FVector4d& U, const FVector4d& V, const FVector3d& X, double A)
	{
		const double R = KerrGeodesic::Radius(X, A);
		const double F = 2.0 * R * R * R / (R * R * R * R + A * A * X.Z * X.Z);
		const double Rho2 = R * R + A * A;
		const FVector4d L(-1.0, (R * X.X + A * X.Y) / Rho2, (R * X.Y - A * X.X) / Rho2, X.Z / R);
		const auto Contract = [&](const FVector4d& W) { return L.X * W.X + L.Y * W.Y + L.Z * W.Z + L.W * W.W; };
		return -U.X * V.X + U.Y * V.Y + U.Z * V.Z + U.W * V.W - F * Contract(U) * Contract(V);
	}

	const FVector3d Directions[] = {
		FVector3d(1, 0, 0), FVector3d(-1, 0, 0), FVector3d(0, 1, 0), FVector3d(0, 0, 1), FVector3d(0, 0, -1),
		FVector3d(0.3, -0.7, 0.5).GetSafeNormal(), FVector3d(-0.8, 0.2, -0.4).GetSafeNormal()
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMotionStillTest, "BlackHole.Movimiento.Quieta", MotionTestFlags)
bool FMotionStillTest::RunTest(const FString& Parameters)
{
	// La cámara quieta usa la misma tétrada que antes de añadir el movimiento, bit a bit.
	const FVector3d Position(30.0, -20.0, 12.0);
	const FVector3d Forward = -Position.GetSafeNormal();
	const FVector3d Right = Forward.Cross(FVector3d(0, 0, 1)).GetSafeNormal();
	const FVector3d Up = Right.Cross(Forward);
	const KerrGeodesic::FTetrad Expected = KerrGeodesic::MakeStaticTetrad(Position, Forward, Right, Up, -0.9);
	const KerrGeodesic::FTetrad Actual = MakeTetrad(ECameraMotion::Still, {}, Position, Forward, Right, Up, 0.9);
	TestTrue(TEXT("Misma tétrada"), Actual.Time == Expected.Time && Actual.Forward == Expected.Forward
		&& Actual.Right == Expected.Right && Actual.Up == Expected.Up && Actual.Position == Expected.Position);

	// Y el camino nuevo, con la velocidad de la cámara estática, llega a lo mismo salvo el redondeo.
	const double R = 5.0;
	const FVector3d V = LocalVelocity(ECameraMotion::Still, R, Equator, 0.9);
	const FVector3d E[3] = { FVector3d(1, 0, 0), FVector3d(0, 0, -1), FVector3d(0, 1, 0) };
	const KerrGeodesic::FTetrad Boosted = KerrGeodesic::Boost(
		KerrGeodesic::MakeZeroMomentumTetrad(E[0] * R, E[0], E[1], E[2], -0.9), V * -1.0);
	const KerrGeodesic::FTetrad Static = MakeLocalTetrad(ECameraMotion::Still, R, Equator, 0.9);
	for (const FVector3d& N : Directions)
	{
		TestTrue(TEXT("Mismo rayo"), KerrGeodesic::MakeRay(Boosted, N).Q.Equals(KerrGeodesic::MakeRay(Static, N).Q, 1e-10));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMotionTetradTest, "BlackHole.Movimiento.Tetrada", MotionTestFlags)
bool FMotionTetradTest::RunTest(const FString& Parameters)
{
	for (const ECameraMotion Motion : { ECameraMotion::Orbit, ECameraMotion::Fall })
	{
		for (const double Spin : { 0.0, 0.9, -0.998 })
		{
			const FPhase Phase{ 1.0, 0.7 };
			const double R = 1.05 * MinRadius(Motion, Phase, Spin); // Con a = 0,9, la caída está ya en la ergosfera.
			const KerrGeodesic::FTetrad T = MakeLocalTetrad(Motion, R, Phase, Spin);
			const FVector4d Legs[4] = { T.Time, T.Forward, T.Right, T.Up };
			for (int32 I = 0; I < 4; ++I)
			{
				for (int32 J = 0; J < 4; ++J)
				{
					const double Expected = I != J ? 0.0 : (I == 0 ? -1.0 : 1.0);
					TestEqual(FString::Printf(TEXT("Ortonormal %d %d"), I, J), InverseDot(Legs[I], Legs[J], T.Position, -Spin), Expected, 1e-8);
				}
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMotionAberrationTest, "BlackHole.Movimiento.AberracionDoppler", MotionTestFlags)
bool FMotionAberrationTest::RunTest(const FString& Parameters)
{
	// Lejos del agujero queda la relatividad especial. El rayo trazado sale hacia N; el fotón llega de N.
	constexpr double Speed = 0.5;
	const double Gamma = 1.0 / FMath::Sqrt(1.0 - Speed * Speed);
	const KerrGeodesic::FTetrad Moving = KerrGeodesic::Boost(
		MakeLocalTetrad(ECameraMotion::Still, 1.0e8, Equator, 0.0), FVector3d(0, 0, -Speed));
	for (const FVector3d& Seen : Directions)
	{
		// Se mueve hacia +phi: lo que viene de delante se ve azulado y apiñado hacia delante.
		TestEqual(TEXT("Doppler"), SeenEnergy(Moving, Seen), 1.0 / (Gamma * (1.0 - Speed * Seen.Z)), 1e-6);
		const FVector3d Source = KerrGeodesic::Derivative(KerrGeodesic::MakeRay(Moving, Seen), 0.0).DX.GetSafeNormal();
		TestEqual(TEXT("Aberración"), Source.Y, (Seen.Z - Speed) / (1.0 - Speed * Seen.Z), 1e-6);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMotionOrbitTest, "BlackHole.Movimiento.Orbita", MotionTestFlags)
bool FMotionOrbitTest::RunTest(const FString& Parameters)
{
	for (const double Spin : { 0.0, 0.9, -0.7 })
	{
		// En el ecuador, las fórmulas cerradas de Bardeen, Press y Teukolsky (1972).
		constexpr double R = 9.0;
		const double Omega = Kerr::OrbitalFrequency(R, Spin);
		const double Ut = Kerr::OrbitalTimeComponent(R, Spin);
		const FPoint Next = Advance(ECameraMotion::Orbit, { R, 0.0, Equator }, Spin, 100.0);
		TestEqual(TEXT("Velocidad angular"), Next.Phi / (100.0 * Omega), 1.0, 1e-9);
		TestEqual(TEXT("El radio no cambia"), Next.Radius, R);
		TestEqual(TEXT("Reloj"), ClockRate(ECameraMotion::Orbit, R, Equator, Spin) * Ut, 1.0, 1e-9);
		// Un fotón con E = 1 y momento angular Lambda llega con energía u^t (1 - Omega Lambda).
		const KerrGeodesic::FTetrad T = MakeLocalTetrad(ECameraMotion::Orbit, R, Equator, Spin);
		for (const FVector3d& N : Directions)
		{
			const KerrGeodesic::FState Ray = KerrGeodesic::MakeRay(T, N);
			TestEqual(TEXT("El rayo es nulo"), KerrGeodesic::Hamiltonian(Ray, -Spin), 0.0, 1e-10);
			TestEqual(TEXT("Energía medida"), SeenEnergy(T, N), Ut * (1.0 + Omega * KerrGeodesic::AngularMomentum(Ray)), 1e-9);
		}
	}

	// Schwarzschild: 1 / sqrt(r - 2) con cualquier inclinación, y una vuelta cierra.
	const FPhase Tilted{ 0.6, 1.1 };
	TestEqual(TEXT("Velocidad local"), LocalVelocity(ECameraMotion::Orbit, 12.0, Tilted, 0.0).Length(), 1.0 / FMath::Sqrt(10.0), 1e-12);
	const FPoint Turn = Advance(ECameraMotion::Orbit, { 12.0, 0.0, Tilted }, 0.0, 2.0 * UE_DOUBLE_PI * FMath::Pow(12.0, 1.5));
	TestEqual(TEXT("Vuelta completa"), Turn.Phi, 2.0 * UE_DOUBLE_PI, 1e-6);
	TestEqual(TEXT("y misma fase"), Turn.Phase.Phase, Tilted.Phase, 1e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMotionInclinedOrbitTest, "BlackHole.Movimiento.OrbitaInclinada", MotionTestFlags)
bool FMotionInclinedOrbitTest::RunTest(const FString& Parameters)
{
	// Una geodésica de radio constante anula el potencial radial de Carter y su derivada, en todos sus puntos.
	for (const double Spin : { 0.9, -0.9 })
	{
		constexpr double R = 7.0;
		constexpr double Tilt = 0.8;
		for (const double Angle : { 0.0, 0.9, 2.0, 4.0 })
		{
			const FPhase Phase{ Tilt, Angle };
			const KerrGeodesic::FTetrad T = MakeLocalTetrad(ECameraMotion::Orbit, R, Phase, Spin);
			const double E = -T.Time.X;
			const double L = -(T.Position.X * T.Time.Z - T.Position.Y * T.Time.Y); // Tiempo invertido.
			const double Gamma = 1.0 / FMath::Sqrt(1.0 - LocalVelocity(ECameraMotion::Orbit, R, Phase, Spin).SquaredLength());
			const double Cos2 = FMath::Square(FMath::Cos(Phase.Theta()));
			const double UTheta = LocalVelocity(ECameraMotion::Orbit, R, Phase, Spin).Y * Gamma * FMath::Sqrt(R * R + Spin * Spin * Cos2);
			const double Q = UTheta * UTheta + Cos2 * (Spin * Spin * (1.0 - E * E) + L * L / (1.0 - Cos2));
			const auto Potential = [&](double X)
			{
				return FMath::Square(E * (X * X + Spin * Spin) - Spin * L)
					- (X * X - 2.0 * X + Spin * Spin) * (X * X + FMath::Square(L - Spin * E) + Q);
			};
			constexpr double H = 1e-3;
			TestEqual(TEXT("Potencial radial"), Potential(R), 0.0, 1e-8);
			TestEqual(TEXT("y su derivada"), (Potential(R + H) - Potential(R - H)) / (2.0 * H), 0.0, 1e-5);
		}
	}

	// Precesión de Lense y Thirring del plano de la órbita: 4 pi a / r^(3/2) por vuelta, lejos.
	constexpr double Far = 1.0e4;
	constexpr double Spin = 0.9;
	const FPhase Start{ 1.0, 0.0 };
	const FPoint Turn = Advance(ECameraMotion::Orbit, { Far, 0.0, Start }, Spin, 2.0 * UE_DOUBLE_PI * FMath::Pow(Far, 1.5));
	const double PhaseLeft = FMath::Fmod(Turn.Phase.Phase + UE_DOUBLE_PI, 2.0 * UE_DOUBLE_PI) - UE_DOUBLE_PI;
	const double Precession = Turn.Phi - 2.0 * UE_DOUBLE_PI - PhaseLeft / FMath::Sin(Start.Tilt);
	TestEqual(TEXT("Precesión"), Precession / (4.0 * UE_DOUBLE_PI * Spin / FMath::Pow(Far, 1.5)), 1.0, 0.03);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMotionFallTest, "BlackHole.Movimiento.Caida", MotionTestFlags)
bool FMotionFallTest::RunTest(const FString& Parameters)
{
	// Schwarzschild: v = sqrt(2 / r), y t(r) y tau(r) en forma cerrada.
	const auto CoordinateTime = [](double R)
	{
		const double X = FMath::Sqrt(0.5 * R);
		return -2.0 * (2.0 / 3.0 * X * X * X + 2.0 * X - FMath::Loge((X + 1.0) / (X - 1.0)));
	};
	for (const double R : { 30.0, 6.0, 2.1 })
	{
		TestEqual(TEXT("Velocidad local"), LocalVelocity(ECameraMotion::Fall, R, Equator, 0.0).X, -FMath::Sqrt(2.0 / R), 1e-12);
		TestEqual(TEXT("Reloj"), ClockRate(ECameraMotion::Fall, R, Equator, 0.0), 1.0 - 2.0 / R, 1e-12);
		const FPoint Next = Advance(ECameraMotion::Fall, { 40.0, 0.0, Equator }, 0.0, CoordinateTime(R) - CoordinateTime(40.0));
		TestEqual(TEXT("Trayectoria"), Next.Radius, R, 1e-6);
		// Un fotón radial que la alcanza por detrás se ve con energía 1 / (1 + sqrt(2 / r)).
		const KerrGeodesic::FTetrad T = MakeLocalTetrad(ECameraMotion::Fall, R, Equator, 0.0);
		TestEqual(TEXT("Corrimiento al rojo del cielo"), SeenEnergy(T, FVector3d(1, 0, 0)), 1.0 / (1.0 + FMath::Sqrt(2.0 / R)), 1e-9);
	}

	// Kerr: conserva E = 1 y L = 0 a cualquier latitud, y se detiene en el radio mínimo.
	for (const double Spin : { 0.9, -0.998 })
	{
		const FPhase Phase{ 0.9, 0.0 };
		const FPoint End = Advance(ECameraMotion::Fall, { 20.0, 0.0, Phase }, Spin, 1000.0);
		TestEqual(TEXT("Se detiene antes del horizonte"), End.Radius, MinRadius(ECameraMotion::Fall, Phase, Spin), 1e-12);
		TestTrue(TEXT("y cerca de él"), End.Radius > Kerr::HorizonRadius(Spin) && End.Radius < 1.3 * Kerr::HorizonRadius(Spin));
		const KerrGeodesic::FTetrad T = MakeLocalTetrad(ECameraMotion::Fall, End.Radius, Phase, Spin);
		TestEqual(TEXT("Energía"), -T.Time.X, 1.0, 1e-9);
		TestEqual(TEXT("Momento angular"), T.Position.X * T.Time.Z - T.Position.Y * T.Time.Y, 0.0, 1e-9);
	}

	// El reloj con el que se ve el disco avanza siempre: el retardo de la luz no lo hace retroceder al final.
	double Previous = -1.0e9;
	for (double R = 20.0; R > 2.04; R = 2.0 + 0.8 * (R - 2.0))
	{
		// Fotón radial que llega de r = 30: sale en t - (retardo de Kerr-Schild del trazado).
		const auto Delay = [](double X) { return X + 4.0 * FMath::Loge(X - 2.0); };
		const double Emitted = CoordinateTime(R) + FallClockOffset(R, 0.0) - (Delay(30.0) - Delay(R));
		TestTrue(TEXT("Avanza"), Emitted > Previous);
		Previous = Emitted;
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMotionLimitsTest, "BlackHole.Movimiento.Limites", MotionTestFlags)
bool FMotionLimitsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Órbita, a = 0: 1 / sqrt(r - 2) = 0,9"), MinRadius(ECameraMotion::Orbit, Equator, 0.0), 2.0 + 1.0 / 0.81, 1e-6);
	for (const double Spin : { -0.998, -0.5, 0.0, 0.5, 0.9, 0.998 })
	{
		for (const double Tilt : { 0.01, 0.8, UE_DOUBLE_HALF_PI })
		{
			const double R = MinRadius(ECameraMotion::Orbit, { Tilt, 0.0 }, Spin);
			for (double Factor = 1.0; Factor < 200.0; Factor *= 1.2)
			{
				const double Speed = LocalVelocity(ECameraMotion::Orbit, R * Factor, { Tilt, 0.4 }, Spin).Length();
				TestTrue(TEXT("Más lento que la luz"), Speed > 0.0 && Speed < 0.95);
			}
		}
		TestTrue(TEXT("Fuera de la órbita del fotón"),
			MinRadius(ECameraMotion::Orbit, Equator, Spin) > Kerr::PhotonOrbitRadius(Spin));
	}

	// Al soltarse de una órbita inclinada, la caída empieza en cualquier fase: el límite es el de esa colatitud.
	for (const FPhase& Phase : { FPhase{ 0.3, UE_DOUBLE_HALF_PI }, FPhase{ 0.05, UE_DOUBLE_HALF_PI }, FPhase{ 0.8, 0.7 } })
	{
		const FPoint End = Advance(ECameraMotion::Fall, { 20.0, 0.0, Phase }, 0.998, 1000.0);
		const double Speed = LocalVelocity(ECameraMotion::Fall, End.Radius, Phase, 0.998).Length();
		TestEqual(TEXT("Factor de Lorentz al detenerse"), 1.0 / FMath::Sqrt(1.0 - Speed * Speed), MaxFallGamma, 1e-6);
	}

	// Pasos de la GPU: solo la órbita pegada al horizonte necesita más.
	const auto Steps = [](ECameraMotion Motion, double Spin) { return TraceSteps(Motion, MinRadius(Motion, Equator, Spin), Equator, Spin, 1300); };
	TestTrue(TEXT("Órbita a espín extremo"), Steps(ECameraMotion::Orbit, 0.998) >= 3122);
	TestEqual(TEXT("Órbita con a = 0,9"), Steps(ECameraMotion::Orbit, 0.9), 1300);
	TestEqual(TEXT("Caída"), Steps(ECameraMotion::Fall, 0.998), 1300);
	TestEqual(TEXT("Quieta"), TraceSteps(ECameraMotion::Still, MinStillRadius, Equator, 0.998, 1300), 1300);

	// Con la vista de geodésicas abierta, el espín puede dejar al observador dentro del horizonte.
	KerrGeodesic::FObserver Observer;
	Observer.Motion = ECameraMotion::Fall;
	Observer.Position = FVector3d(1.5, 0.0, 0.0);
	TestEqual(TEXT("Se aparta"), KerrGeodesic::MakeObserverTetrad(Observer, 0.0).Position.Length(), 2.0 / (1.0 - 1.0 / 36.0), 1e-9);

	// En la ergosfera hay rayos sin energía positiva en el infinito: no se dibujan, y los demás acaban en algún sitio.
	Observer.Position = FVector3d(MinRadius(ECameraMotion::Fall, Equator, 0.998), 0.0, 0.0);
	KerrGeodesic::FFanSettings Fan;
	Fan.Spin = 0.998;
	Fan.HalfAngle = 1.0;
	Fan.Roll = 0.0;
	const TArray<KerrGeodesic::FPath> Paths = KerrGeodesic::TraceFan(Observer, Fan);
	TestTrue(TEXT("Descarta algunos"), Paths.Num() > 0 && Paths.Num() < Fan.NumRays);
	for (const KerrGeodesic::FPath& Path : Paths)
	{
		TestTrue(TEXT("Rayo resuelto"), Path.Fate != KerrGeodesic::EFate::StepLimit);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMotionShadowTest, "BlackHole.Movimiento.Sombra", MotionTestFlags)
bool FMotionShadowTest::RunTest(const FString& Parameters)
{
	// Synge (1966) para la cámara estática en Schwarzschild, con la aberración de la que cae.
	const double SinStatic = FMath::Sqrt(27.0) * FMath::Sqrt(1.0 - 2.0 / 10.0) / 10.0;
	const double Fall = FMath::Sqrt(0.2);
	const double CosStatic = FMath::Sqrt(1.0 - SinStatic * SinStatic);
	for (const FVector3d& N : ShadowEdge(10.0, 1.2, 0.0, LocalVelocity(ECameraMotion::Fall, 10.0, { 1.2, 0.0 }, 0.0), 9))
	{
		TestEqual(TEXT("Radio de la sombra"), -N.X, (CosStatic + Fall) / (1.0 + Fall * CosStatic), 1e-9);
	}

	// El integrador y la curva de Bardeen son caminos independientes: justo dentro cae y justo fuera escapa.
	constexpr double Margin = 1.0e-3;
	struct FCase { ECameraMotion Motion; double Radius; FPhase Phase; double Spin; };
	const FCase Cases[] = {
		{ ECameraMotion::Orbit, 30.0, Equator, 0.9 }, { ECameraMotion::Orbit, 8.0, { 1.0, 0.7 }, 0.9 },
		{ ECameraMotion::Orbit, 7.0, { 1.3, 2.0 }, -0.998 }, { ECameraMotion::Orbit, 6.0, { 1.1, 0.4 }, 0.0 },
		{ ECameraMotion::Fall, 20.0, { 1.2, 0.0 }, 0.9 }, { ECameraMotion::Fall, 3.0, { 1.2, 0.0 }, 0.9 },
		{ ECameraMotion::Fall, 2.04, { 1.2, 0.0 }, 0.0 }, { ECameraMotion::Fall, 1.51, Equator, 0.9 },
		{ ECameraMotion::Fall, 1.26, { 1.2, 0.0 }, -0.998 }
	};
	for (const FCase& Case : Cases)
	{
		const auto& [Motion, Radius, Phase, Spin] = Case;
		const FString Name = FString::Printf(TEXT("mov %d, r %.2f, a %.3f"), int32(Motion), Radius, Spin);
		const TArray<FVector3d> Edge = ShadowEdge(Radius, Phase.Theta(), Spin, LocalVelocity(Motion, Radius, Phase, Spin), 17);
		TestTrue(Name + TEXT(": hay curva"), Edge.Num() > 10);
		FVector3d Center = FVector3d::ZeroVector;
		for (const FVector3d& Direction : Edge)
		{
			TestEqual(Name + TEXT(": dirección unitaria"), Direction.Length(), 1.0, 1e-7);
			Center += Direction / Edge.Num();
		}
		const KerrGeodesic::FTetrad T = MakeLocalTetrad(Motion, Radius, Phase, Spin);
		const auto Falls = [&](const FVector3d& Direction)
		{
			KerrGeodesic::FState State = KerrGeodesic::MakeRay(T, Direction.GetSafeNormal());
			return KerrGeodesic::Trace(State, -Spin, 0.02, 400.0, 20000) == KerrGeodesic::EOutcome::Captured;
		};
		int32 Wrong = 0;
		for (const FVector3d& Direction : Edge)
		{
			Wrong += Falls(FMath::Lerp(Center, Direction, 1.0 - Margin)) ? 0 : 1;
			Wrong += Falls(FMath::Lerp(Center, Direction, 1.0 + Margin)) ? 1 : 0;
		}
		TestEqual(Name + TEXT(": puntos del borde mal clasificados"), Wrong, 0);

		// Caso negativo: el borde de la cámara estática no vale para la que se mueve.
		if (Radius > 5.0)
		{
			int32 Mismatches = 0;
			for (const FVector3d& Direction : ShadowEdge(Radius, Phase.Theta(), Spin, LocalVelocity(ECameraMotion::Still, Radius, Phase, Spin), 17))
			{
				Mismatches += Falls(FMath::Lerp(Center, Direction, 1.0 - Margin)) && !Falls(FMath::Lerp(Center, Direction, 1.0 + Margin)) ? 0 : 1;
			}
			TestTrue(Name + TEXT(": sin la velocidad, falla"), Mismatches > 5);
		}
	}
	return true;
}
