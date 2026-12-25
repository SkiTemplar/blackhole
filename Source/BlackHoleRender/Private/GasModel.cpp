#include "GasModel.h"

#include "BlackHoleParams.h"
#include "KerrPhysics.h"

#include <cmath>

namespace
{
	constexpr double ElectronTemperature = 5.930e9; // m c^2 / k, en kelvin.
	constexpr double DensitySlope = 1.1;
	constexpr double TemperatureSlope = 0.84;
	// e^2 / (sqrt(3) c) / (4 m_e nu), en cgs y a 230 GHz: Mahadevan entre la función fuente.
	constexpr double OpacityConstant = 5.286e-15;
	// B^2 = 8 pi n m_p c^2 / (6 beta r).
	constexpr double FieldConstant = 6.297e-3;
	// 2 nu / (3 nu_b) para B = 1 G.
	constexpr double FrequencyConstant = 54777.0;
	constexpr double ReferenceRadius = 4.0;
	constexpr double ReferenceLength = 4.0;
}

namespace GasModel
{
	FGas MakeGas(const FBlackHoleParams& P)
	{
		return { P.Spin, P.MassSolar, P.GasDensity, P.GasThickness, P.DiskOuterRadius, P.GasTemperature, P.GasBeta };
	}

	FScales MakeScales(const FGas& Gas)
	{
		constexpr double CentimetersPerMeter = 100.0;
		return {
			Gas.Temperature / ElectronTemperature,
			OpacityConstant * Gas.Density * Kerr::GravitationalRadiusMeters(Gas.MassSolar) * CentimetersPerMeter,
			FMath::Sqrt(FieldConstant * Gas.Density / Gas.Beta)
		};
	}

	FSample Evaluate(const FGas& Gas, double R, double CosTheta, double FrequencyRatio)
	{
		if (R >= Gas.OuterRadius)
		{
			return {};
		}
		const FScales Scales = MakeScales(Gas);
		const double Vertical = CosTheta / Gas.Thickness;
		const double Edge = 1.0 - FMath::SmoothStep(0.5, 1.0, R / Gas.OuterRadius);
		const double Density = Edge * FMath::Pow(0.5 * R, -DensitySlope) * FMath::Exp(-0.5 * Vertical * Vertical);
		const double Theta = Scales.Temperature * FMath::Pow(0.5 * R, -TemperatureSlope);
		const double Field = Scales.Field * FMath::Sqrt(Density / R);
		const double X = FrequencyConstant * FrequencyRatio / FMath::Max(Field * Theta * Theta, 1e-30);
		const double Emission = 4.0505 * FMath::Pow(X, -1.0 / 6.0)
			* (1.0 + 0.40 * FMath::Pow(X, -0.25) + 0.5316 * FMath::Pow(X, -0.5))
			* FMath::Exp(-1.8899 * FMath::Pow(X, 1.0 / 3.0));
		const double Opacity = Scales.Opacity * Density * Emission / (Theta * Theta * Theta * FrequencyRatio);
		return { Opacity * Theta * FrequencyRatio * FrequencyRatio, Opacity };
	}

	double EmittedEnergy(const KerrGeodesic::FState& State, double A, const FFlow& Flow)
	{
		// Métrica inversa de Boyer-Lindquist por Sigma Delta; E y L_z valen lo mismo en Kerr-Schild.
		const double R = KerrGeodesic::Radius(State.X, A);
		const double Cos2 = FMath::Square(State.X.Z / R);
		const double Sin2 = FMath::Max(1.0 - Cos2, 1e-6);
		const double Rho2 = R * R + A * A;
		const double Delta = Rho2 - 2.0 * R;
		const double SigmaDelta = (R * R + A * A * Cos2) * Delta;
		const double Tt = Rho2 * Rho2 - A * A * Delta * Sin2;
		const double PhiPhi = Delta / Sin2 - A * A;
		const double Cylindrical = R * FMath::Sqrt(Sin2);
		const double Momentum = Flow.Momentum * Cylindrical * FMath::Sqrt(Cylindrical) / (1.0 + Cylindrical);
		// El fotón real recorre el rayo al revés: su momento angular es el opuesto al trazado.
		const double Lambda = -KerrGeodesic::AngularMomentum(State);
		// Con u_t = -Ut y u_phi = l Ut, la caída es una fracción de la que tendría el gas con u_t = -1.
		const double Norm = (Tt - 4.0 * A * R * Momentum - Momentum * Momentum * PhiPhi) / SigmaDelta;
		const double Radial = FMath::Square(Flow.Infall) * FMath::Max(Norm - 1.0, 0.0);
		const double Ut = FMath::Sqrt((1.0 + Radial) / Norm);
		const double Rotation = Ut * (Tt - 2.0 * A * R * (Momentum + Lambda) - Lambda * Momentum * PhiPhi) / SigmaDelta;
		// Delta por el momento radial del fotón real, desde el rayo trazado: Kerr-Schild y tiempo invertido.
		const double TraceSpin = -A;
		const FVector3d Radius((R * State.X.X + TraceSpin * State.X.Y) / Rho2, (R * State.X.Y - TraceSpin * State.X.X) / Rho2, State.X.Z / R);
		const double PhotonRadial = 2.0 * R - A * Lambda - Delta * Radius.Dot(State.Q);
		return Rotation + FMath::Sqrt(Radial / SigmaDelta) * PhotonRadial;
	}

	float Absorbed(float Depth)
	{
		return Depth < 1e-2f ? Depth * (1.0f - Depth * (0.5f - Depth / 6.0f)) : 1.0f - FMath::Exp(-Depth);
	}

	double ReferenceIntensity(const FGas& Gas)
	{
		const FSample Sample = Evaluate(Gas, ReferenceRadius, 0.0, 1.0);
		const double Depth = FMath::Max(Sample.Opacity * ReferenceLength, 1e-12);
		return FMath::Max(Sample.Emission * ReferenceLength * -std::expm1(-Depth) / Depth, 1e-12);
	}

	double Integrate(const FRay& Ray, TFunctionRef<FSample(double, double, double)> Sampler)
	{
		constexpr int32 MaxSteps = 4000;
		const double A = -Ray.Spin;
		const double Horizon = Kerr::HorizonRadius(Ray.Spin);
		KerrGeodesic::FState State = Ray.State;
		double Intensity = 0.0;
		double Transmittance = 1.0;
		double PreviousR = KerrGeodesic::Radius(State.X, A);
		for (int32 I = 0; I < MaxSteps && Transmittance > 1e-4; ++I)
		{
			// El mismo incremento afín que aplica KerrGeodesic::Step.
			const double H = Ray.StepScale * PreviousR / KerrGeodesic::Derivative(State, A).DX.Length();
			const KerrGeodesic::FState Middle = KerrGeodesic::Step(State, A, 0.5 * Ray.StepScale);
			State = KerrGeodesic::Step(State, A, Ray.StepScale);
			const double R = KerrGeodesic::Radius(State.X, A);
			if (R < Horizon || (R > Ray.OuterRadius && R > PreviousR))
			{
				break;
			}
			PreviousR = R;
			const double MiddleR = KerrGeodesic::Radius(Middle.X, A);
			if (MiddleR >= Ray.OuterRadius)
			{
				continue;
			}
			// I_nu / nu^3 es invariante y la longitud que mide el gas es su energía por el incremento afín.
			const double Energy = EmittedEnergy(Middle, Ray.Spin, Ray.Flow);
			const double Ratio = Energy / Ray.LocalEnergy;
			const FSample Sample = Sampler(MiddleR, Middle.X.Z / MiddleR, Ratio);
			const double Depth = Sample.Opacity * Energy * H;
			const double Escape = Depth > 1e-9 ? -std::expm1(-Depth) / Depth : 1.0;
			Intensity += Transmittance * Sample.Emission * Energy * H * Escape / (Ratio * Ratio * Ratio);
			Transmittance *= std::exp(-Depth);
		}
		return Intensity;
	}
}
