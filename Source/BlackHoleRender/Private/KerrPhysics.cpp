#include "KerrPhysics.h"

namespace
{
	constexpr double SpeedOfLight = 2.99792458e8;            // m/s
	constexpr double SolarGravParameter = 1.32712440018e20;  // G * M_sol, m^3/s^2
	constexpr double StefanBoltzmann = 5.670374419e-8;       // W/(m^2 K^4)
	constexpr double EddingtonWattsPerSolarMass = 1.257e31;  // Hidrógeno ionizado
	constexpr double MinSpinForClosedForm = 1e-5;

	/** La forma cerrada del flujo tiene un 0/0 evitable en A = 0. */
	double AvoidZeroSpin(double A)
	{
		if (FMath::Abs(A) >= MinSpinForClosedForm)
		{
			return A;
		}
		return A < 0.0 ? -MinSpinForClosedForm : MinSpinForClosedForm;
	}

	/** Máximo de Function(r) entre 1 y 5 veces la ISCO, donde cae siempre el pico del disco. */
	double MaxOverInnerDisk(double A, TFunctionRef<double(double)> Function)
	{
		constexpr int32 NumSamples = 400;
		const double Isco = Kerr::IscoRadius(A);
		double Peak = 0.0;
		for (int32 I = 1; I <= NumSamples; ++I)
		{
			Peak = FMath::Max(Peak, Function(Isco * (1.0 + 4.0 * I / NumSamples)));
		}
		return Peak;
	}
}

namespace Kerr
{
	double HorizonRadius(double A)
	{
		return 1.0 + FMath::Sqrt(FMath::Max(0.0, 1.0 - A * A));
	}

	double IscoRadius(double A)
	{
		const double Z1 = 1.0 + FMath::Pow(1.0 - A * A, 1.0 / 3.0)
			* (FMath::Pow(1.0 + A, 1.0 / 3.0) + FMath::Pow(1.0 - A, 1.0 / 3.0));
		const double Z2 = FMath::Sqrt(3.0 * A * A + Z1 * Z1);
		const double Root = FMath::Sqrt(FMath::Max(0.0, (3.0 - Z1) * (3.0 + Z1 + 2.0 * Z2)));
		return 3.0 + Z2 - (A >= 0.0 ? Root : -Root);
	}

	double PhotonOrbitRadius(double A)
	{
		return 2.0 * (1.0 + FMath::Cos(2.0 / 3.0 * FMath::Acos(-A)));
	}

	double CriticalImpactParameter(double A)
	{
		return 3.0 * FMath::Sqrt(PhotonOrbitRadius(A)) - A;
	}

	double OrbitalFrequency(double R, double A)
	{
		return 1.0 / (R * FMath::Sqrt(R) + A);
	}

	double OrbitalTimeComponent(double R, double A)
	{
		const double R32 = R * FMath::Sqrt(R);
		return (1.0 + A / R32) / FMath::Sqrt(1.0 - 3.0 / R + 2.0 * A / R32);
	}

	double OrbitalEnergy(double R, double A)
	{
		const double R32 = R * FMath::Sqrt(R);
		return (1.0 - 2.0 / R + A / R32) / FMath::Sqrt(1.0 - 3.0 / R + 2.0 * A / R32);
	}

	double RadiativeEfficiency(double A)
	{
		return 1.0 - OrbitalEnergy(IscoRadius(A), A);
	}

	double PageThorneFlux(double R, double InA)
	{
		const double A = AvoidZeroSpin(InA);
		const double Isco = IscoRadius(A);
		if (R <= Isco)
		{
			return 0.0;
		}

		const double X = FMath::Sqrt(R);
		const double X0 = FMath::Sqrt(Isco);
		const double AcosA = FMath::Acos(A);
		const double Roots[3] = {
			2.0 * FMath::Cos((AcosA - UE_DOUBLE_PI) / 3.0),
			2.0 * FMath::Cos((AcosA + UE_DOUBLE_PI) / 3.0),
			-2.0 * FMath::Cos(AcosA / 3.0)
		};

		double Sum = X - X0 - 1.5 * A * FMath::Loge(X / X0);
		for (int32 I = 0; I < 3; ++I)
		{
			const double Xi = Roots[I];
			const double Xj = Roots[(I + 1) % 3];
			const double Xk = Roots[(I + 2) % 3];
			Sum -= 3.0 * FMath::Square(Xi - A) / (Xi * (Xi - Xj) * (Xi - Xk))
				* FMath::Loge((X - Xi) / (X0 - Xi));
		}

		const double Shape = 1.5 * Sum / (X * X * (X * X * X - 3.0 * X + 2.0 * A));
		return FMath::Max(0.0, Shape / (4.0 * UE_DOUBLE_PI * R));
	}

	double LimbDarkening(double Mu)
	{
		constexpr double Slope = 2.06;
		return (1.0 + Slope * Mu) / (1.0 + 2.0 * Slope / 3.0);
	}

	double GravitationalRadiusMeters(double MassSolar)
	{
		return SolarGravParameter * MassSolar / FMath::Square(SpeedOfLight);
	}

	double GravitationalTimeSeconds(double MassSolar)
	{
		return GravitationalRadiusMeters(MassSolar) / SpeedOfLight;
	}

	double DiskTemperature(double R, double A, double MassSolar, double EddingtonRatio)
	{
		const double AccretedPower = EddingtonRatio * EddingtonWattsPerSolarMass * MassSolar / RadiativeEfficiency(A);
		const double Flux = PageThorneFlux(R, A) * AccretedPower / FMath::Square(GravitationalRadiusMeters(MassSolar));
		return FMath::Pow(Flux / StefanBoltzmann, 0.25);
	}

	double PeakDiskTemperature(double A, double MassSolar, double EddingtonRatio)
	{
		return MaxOverInnerDisk(A, [=](double R) { return DiskTemperature(R, A, MassSolar, EddingtonRatio); });
	}

	double PeakPolarTemperature(double A, double MassSolar, double EddingtonRatio)
	{
		return MaxOverInnerDisk(A, [=](double R)
		{
			return DiskTemperature(R, A, MassSolar, EddingtonRatio) / OrbitalTimeComponent(R, A);
		});
	}
}
