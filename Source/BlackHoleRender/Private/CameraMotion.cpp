#include "CameraMotion.h"

#include "KerrPhysics.h"

namespace
{
	/** Métrica de Boyer-Lindquist en un punto, vista por el observador de momento angular nulo. */
	struct FLocalMetric
	{
		double Sigma, Delta;
		double Lapse;     // Ritmo de su reloj.
		double Drag;      // Su velocidad angular.
		double PhiLength; // sqrt(g_phiphi).
	};

	FLocalMetric EvaluateMetric(double R, double Theta, double A)
	{
		const double Sin2 = FMath::Square(FMath::Sin(Theta));
		const double Rho2 = R * R + A * A;
		const double Sigma = R * R + A * A * (1.0 - Sin2);
		const double Delta = Rho2 - 2.0 * R;
		const double Big = Rho2 * Rho2 - A * A * Delta * Sin2;
		return { Sigma, Delta, FMath::Sqrt(Delta * Sigma / Big), 2.0 * A * R / Big, FMath::Sqrt(Big * Sin2 / Sigma) };
	}

	/** Constantes de la órbita de radio constante cuyo extremo está en Tilt. */
	struct FOrbitConstants
	{
		double Energy = 0.0;
		double AngularMomentum = 0.0;
		bool bExists = false;
	};

	FOrbitConstants MakeOrbit(double R, double Tilt, double A)
	{
		// En el extremo la velocidad solo tiene componente phi, y la aceleración radial nula exige
		// g_tt,r + 2 W g_tphi,r + W^2 g_phiphi,r = 0. En el ecuador es la órbita de Bardeen, Press y Teukolsky (1972).
		const double Sin2 = FMath::Square(FMath::Sin(Tilt));
		const double Sigma = R * R + A * A * (1.0 - Sin2);
		const double Mass = 2.0 * R / Sigma;
		const double DrMass = 2.0 * (Sigma - 2.0 * R * R) / (Sigma * Sigma);
		const double DrTPhi = -A * Sin2 * DrMass;
		const double DrPhiPhi = Sin2 * (2.0 * R + A * A * Sin2 * DrMass);
		const double Discriminant = DrTPhi * DrTPhi - DrMass * DrPhiPhi;
		if (Discriminant < 0.0)
		{
			return {};
		}
		const double W = (-DrTPhi + FMath::Sqrt(Discriminant)) / DrPhiPhi;

		const double TT = Mass - 1.0;
		const double TPhi = -A * Sin2 * Mass;
		const double PhiPhi = Sin2 * (R * R + A * A + A * A * Sin2 * Mass);
		const double Norm = -(TT + 2.0 * W * TPhi + W * W * PhiPhi);
		if (Norm <= 0.0)
		{
			return {};
		}
		const double Ut = 1.0 / FMath::Sqrt(Norm);
		return { -(TT + W * TPhi) * Ut, (TPhi + W * PhiPhi) * Ut, true };
	}

	double OrbitGamma(const FOrbitConstants& Orbit, const FLocalMetric& G)
	{
		return (Orbit.Energy - G.Drag * Orbit.AngularMomentum) / G.Lapse;
	}

	/** Sigma dPhase/dtau: con cos(theta) = cos(Tilt) cos(Phase), la ecuación de theta no tiene puntos de retorno. */
	double PhaseMomentum(const FOrbitConstants& Orbit, const CameraMotion::FPhase& Phase, double A)
	{
		const double Cos2 = FMath::Square(FMath::Cos(Phase.Tilt) * FMath::Cos(Phase.Phase));
		return FMath::Sqrt(FMath::Square(Orbit.AngularMomentum / FMath::Sin(Phase.Tilt))
			+ A * A * (1.0 - Orbit.Energy * Orbit.Energy) * (1.0 - Cos2));
	}

	/** Derivada de (r, phi, fase) respecto al tiempo coordenado. */
	FVector3d Rates(ECameraMotion Motion, const CameraMotion::FPoint& Point, double A)
	{
		const FLocalMetric G = EvaluateMetric(Point.Radius, Point.Phase.Theta(), A);
		if (Motion == ECameraMotion::Fall)
		{
			const double DR = CameraMotion::LocalVelocity(Motion, Point.Radius, Point.Phase, A).X * G.Lapse * FMath::Sqrt(G.Delta / G.Sigma);
			// En el tiempo invertido del trazado, phi_KS = phi_BL - (A / Delta) dr.
			return FVector3d(DR, G.Drag - A / G.Delta * DR, 0.0);
		}
		const FOrbitConstants Orbit = MakeOrbit(Point.Radius, Point.Phase.Tilt, A);
		const double Gamma = OrbitGamma(Orbit, G);
		return FVector3d(0.0,
			G.Drag + G.Lapse * Orbit.AngularMomentum / (G.PhiLength * G.PhiLength * Gamma),
			PhaseMomentum(Orbit, Point.Phase, A) * G.Lapse / (G.Sigma * Gamma));
	}

	CameraMotion::FPoint Moved(const CameraMotion::FPoint& Point, const FVector3d& Rate, double H)
	{
		CameraMotion::FPoint Result = Point;
		Result.Radius += Rate.X * H;
		Result.Phi += Rate.Y * H;
		Result.Phase.Phase += Rate.Z * H;
		return Result;
	}

	/** Dirección (r, theta, phi) en la que se ve un fotón con E = 1, Lambda y Eta que viene de su órbita esférica en P. */
	FVector3d SeenDirection(const FVector3d& Momentum, double Energy, const FVector3d& V)
	{
		const double Speed2 = V.SquaredLength();
		const double Gamma = 1.0 / FMath::Sqrt(1.0 - Speed2);
		const double Along = Momentum.Dot(V);
		const FVector3d Seen = Momentum + V * ((Speed2 > 0.0 ? (Gamma - 1.0) * Along / Speed2 : 0.0) - Gamma * Energy);
		return Seen * (-1.0 / (Gamma * (Energy - Along)));
	}
}

namespace CameraMotion
{
	double MinRadius(ECameraMotion Motion, const FPhase& Phase, double Spin)
	{
		if (Motion == ECameraMotion::Still)
		{
			return MinStillRadius;
		}
		const double MaxGamma = 1.0 / FMath::Sqrt(1.0 - MaxOrbitSpeed * MaxOrbitSpeed);
		// El límite de la órbita se fija en su extremo, para que no cambie al recorrerla; la caída no cambia de colatitud.
		const double Theta = Motion == ECameraMotion::Fall ? Phase.Theta() : Phase.Tilt;
		const auto IsAllowed = [&](double R)
		{
			const FLocalMetric G = EvaluateMetric(R, Theta, Spin);
			if (Motion == ECameraMotion::Fall)
			{
				return G.Lapse * MaxFallGamma >= 1.0;
			}
			const FOrbitConstants Orbit = MakeOrbit(R, Phase.Tilt, Spin);
			return Orbit.bExists && OrbitGamma(Orbit, G) <= MaxGamma;
		};
		// La velocidad crece hacia dentro, y a 6 M ninguno de los dos movimientos llega a su límite.
		double Inner = Kerr::HorizonRadius(Spin);
		double Outer = 6.0;
		for (int32 I = 0; I < 40; ++I)
		{
			const double Middle = 0.5 * (Inner + Outer);
			(IsAllowed(Middle) ? Outer : Inner) = Middle;
		}
		return Outer;
	}

	int32 TraceSteps(ECameraMotion Motion, double Radius, const FPhase& Phase, double Spin, int32 MaxSteps)
	{
		// La caída no pasa de ese mismo límite, y hasta ahí bastan los pasos de siempre.
		const bool bNearHorizon = Motion == ECameraMotion::Orbit
			&& EvaluateMetric(Radius, Phase.Theta(), Spin).Lapse * MaxFallGamma < 1.0;
		return bNearHorizon ? FMath::CeilToInt32(NearHorizonStepFactor * MaxSteps) : MaxSteps;
	}

	FVector3d LocalVelocity(ECameraMotion Motion, double R, const FPhase& Phase, double Spin)
	{
		const double Theta = Phase.Theta();
		const FLocalMetric G = EvaluateMetric(R, Theta, Spin);
		switch (Motion)
		{
		case ECameraMotion::Orbit:
		{
			const FOrbitConstants Orbit = MakeOrbit(R, Phase.Tilt, Spin);
			checkf(Orbit.bExists, TEXT("No hay órbita en r = %f"), R);
			const double Gamma = OrbitGamma(Orbit, G);
			const double UTheta = FMath::Cos(Phase.Tilt) * FMath::Sin(Phase.Phase) * PhaseMomentum(Orbit, Phase, Spin) / FMath::Sin(Theta);
			return FVector3d(0.0, UTheta / (FMath::Sqrt(G.Sigma) * Gamma), Orbit.AngularMomentum / (G.PhiLength * Gamma));
		}
		case ECameraMotion::Fall:
			// E = 1 y L = 0: el factor de Lorentz local es 1 / Lapse y la velocidad, puramente radial.
			return FVector3d(-FMath::Sqrt(1.0 - G.Lapse * G.Lapse), 0.0, 0.0);
		default:
			// Estática: retrocede respecto al observador al que arrastra el giro.
			return FVector3d(0.0, 0.0, -G.PhiLength * G.Drag / G.Lapse);
		}
	}

	double ClockRate(ECameraMotion Motion, double R, const FPhase& Phase, double Spin)
	{
		return EvaluateMetric(R, Phase.Theta(), Spin).Lapse
			* FMath::Sqrt(1.0 - LocalVelocity(Motion, R, Phase, Spin).SquaredLength());
	}

	FPoint Advance(ECameraMotion Motion, const FPoint& Point, double Spin, double DeltaTime)
	{
		if (Motion == ECameraMotion::Still)
		{
			return Point;
		}
		constexpr double StepAngle = 0.02;
		constexpr double StepFraction = 0.02; // De la distancia al horizonte.
		const double Horizon = Kerr::HorizonRadius(Spin);
		const double Stop = MinRadius(Motion, Point.Phase, Spin);
		FPoint Result = Point;
		double Remaining = DeltaTime;
		while (Remaining > 0.0 && (Motion == ECameraMotion::Orbit || Result.Radius > Stop))
		{
			const FVector3d K1 = Rates(Motion, Result, Spin);
			const double Limit = Motion == ECameraMotion::Fall
				? StepFraction * (Result.Radius - Horizon) / FMath::Abs(K1.X)
				: StepAngle / FMath::Max(FMath::Abs(K1.Y), K1.Z);
			const double H = FMath::Min(Remaining, Limit);
			const FVector3d K2 = Rates(Motion, Moved(Result, K1, 0.5 * H), Spin);
			const FVector3d K3 = Rates(Motion, Moved(Result, K2, 0.5 * H), Spin);
			const FVector3d K4 = Rates(Motion, Moved(Result, K3, H), Spin);
			Result = Moved(Result, K1 + (K2 + K3) * 2.0 + K4, H / 6.0);
			Remaining -= H;
		}
		Result.Radius = FMath::Max(Result.Radius, FMath::Min(Stop, Point.Radius));
		Result.Phase.Phase = FMath::Fmod(Result.Phase.Phase, 2.0 * UE_DOUBLE_PI);
		return Result;
	}

	double FallClockOffset(double R, double Spin)
	{
		const double Root = FMath::Sqrt(1.0 - Spin * Spin);
		const double Outer = 1.0 + Root;
		const double Inner = 1.0 - Root;
		return -(Outer * FMath::Loge(R - Outer) - Inner * FMath::Loge(R - Inner)) / Root;
	}

	KerrGeodesic::FTetrad MakeTetrad(ECameraMotion Motion, const FPhase& Phase, const FVector3d& Position,
		const FVector3d& Forward, const FVector3d& Right, const FVector3d& Up, double Spin)
	{
		if (Motion == ECameraMotion::Still)
		{
			return KerrGeodesic::MakeStaticTetrad(Position, Forward, Right, Up, -Spin);
		}
		const FVector3d V = LocalVelocity(Motion, Position.Length(), Phase, Spin);
		const FVector3d RHat = Position.GetSafeNormal();
		const FVector3d PhiHat = FVector3d(-Position.Y, Position.X, 0.0).GetSafeNormal();
		const FVector3d ThetaHat = PhiHat.Cross(RHat);
		const FVector3d World = RHat * V.X + ThetaHat * V.Y + PhiHat * V.Z;
		return KerrGeodesic::Boost(KerrGeodesic::MakeZeroMomentumTetrad(Position, Forward, Right, Up, -Spin),
			FVector3d(World.Dot(Forward), World.Dot(Right), World.Dot(Up)) * -1.0);
	}

	TArray<FVector3d> ShadowEdge(double R, double Theta, double A, const FVector3d& Velocity, int32 NumRadii)
	{
		check(NumRadii > 1);
		const FLocalMetric G = EvaluateMetric(R, Theta, A);
		const double Cos2 = FMath::Square(FMath::Cos(Theta));
		const double Cot2 = Cos2 / (1.0 - Cos2);
		const double Inner = Kerr::PhotonOrbitRadius(A);
		const double Outer = Kerr::PhotonOrbitRadius(-A);
		const bool bSpherical = FMath::Abs(A) < 1e-6; // Todas las órbitas del fotón están en r = 3.

		TArray<FVector3d> Edge;
		for (int32 I = 0; I < NumRadii; ++I)
		{
			// Muestreo en coseno: la curva gira deprisa junto a los dos extremos.
			const double Cos = FMath::Cos(UE_DOUBLE_PI * I / (NumRadii - 1));
			const double P = bSpherical ? 3.0 : 0.5 * (Inner + Outer) - 0.5 * (Outer - Inner) * Cos;
			const double Lambda = bSpherical ? FMath::Sqrt(27.0) * Cos : (P * P * (3.0 - P) - A * A * (P + 1.0)) / (A * (P - 1.0));
			const double Eta = bSpherical ? 27.0 * (1.0 - Cos * Cos)
				: P * P * P * (4.0 * A * A - P * FMath::Square(P - 3.0)) / FMath::Square(A * (P - 1.0));
			const double ThetaPotential = Eta + A * A * Cos2 - Lambda * Lambda * Cot2;
			if (ThetaPotential < -1e-9)
			{
				continue; // Ese fotón no llega a la latitud del observador.
			}
			const double RadialPotential = FMath::Square(R * R + A * A - A * Lambda) - G.Delta * (Eta + FMath::Square(Lambda - A));
			const double Energy = (1.0 - G.Drag * Lambda) / G.Lapse;
			// Por dentro de su órbita, el fotón llega cayendo.
			const double MomentumR = (R > P ? 1.0 : -1.0) * FMath::Sqrt(FMath::Max(RadialPotential, 0.0) / (G.Sigma * G.Delta));
			for (const double Sign : { -1.0, 1.0 })
			{
				const double MomentumTheta = Sign * FMath::Sqrt(FMath::Max(ThetaPotential, 0.0) / G.Sigma);
				Edge.Add(SeenDirection(FVector3d(MomentumR, MomentumTheta, Lambda / G.PhiLength), Energy, Velocity));
			}
		}
		return Edge;
	}
}
