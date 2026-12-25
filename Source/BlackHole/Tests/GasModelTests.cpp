#include "../BlackHolePresets.h"
#include "GasModel.h"
#include "KerrGeodesic.h"
#include "KerrPhysics.h"
#include "Misc/AutomationTest.h"

#include <cmath>

namespace
{
	constexpr EAutomationTestFlags GasTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	constexpr double MetersPerParsec = 3.0857e16;
	constexpr double CentimetersPerMeter = 100.0;
	constexpr double JanskyPerCgs = 1.0e23;
	constexpr double MicroarcsecondsPerRadian = 206264.806e6;
	constexpr double CameraRadius = 1000.0;

	struct FRadioImage
	{
		int32 Size = 0;
		double Width = 0.0; // En M.
		TArray<double> Pixels;
		double Sum() const
		{
			double Total = 0.0;
			for (const double Value : Pixels) { Total += Value; }
			return Total;
		}
		double PixelWidth() const { return Width / Size; }
	};

	/** Imagen cuadrada de un observador lejano; TraceRay recibe el rayo y la energía que mide la cámara. */
	FRadioImage Render(int32 Size, double Width, double Spin, double InclinationDegrees,
		TFunctionRef<double(const KerrGeodesic::FState&, double)> TraceRay)
	{
		const double Inclination = FMath::DegreesToRadians(InclinationDegrees);
		const FVector3d Outward(FMath::Sin(Inclination), 0.0, FMath::Cos(Inclination));
		const FVector3d Right(0.0, 1.0, 0.0);
		const FVector3d Up(-FMath::Cos(Inclination), 0.0, FMath::Sin(Inclination));
		const KerrGeodesic::FTetrad Tetrad = KerrGeodesic::MakeStaticTetrad(Outward * CameraRadius, -Outward, Right, Up, -Spin);
		FRadioImage Image{ Size, Width, {} };
		for (int32 Y = 0; Y < Size; ++Y)
		{
			for (int32 X = 0; X < Size; ++X)
			{
				const FVector3d N = FVector3d(CameraRadius, ((X + 0.5) / Size - 0.5) * Width, (0.5 - (Y + 0.5) / Size) * Width).GetSafeNormal();
				const FVector4d Raw = Tetrad.Time + Tetrad.Forward * N.X + Tetrad.Right * N.Y + Tetrad.Up * N.Z;
				Image.Pixels.Add(TraceRay(KerrGeodesic::MakeRay(Tetrad, N), -1.0 / Raw.X));
			}
		}
		return Image;
	}

	FRadioImage RenderGas(const GasModel::FGas& Gas, double InclinationDegrees, int32 Size, double Width)
	{
		return Render(Size, Width, Gas.Spin, InclinationDegrees, [&Gas](const KerrGeodesic::FState& State, double LocalEnergy)
		{
			return GasModel::Integrate({ State, LocalEnergy, Gas.Spin, 0.08, Gas.OuterRadius, { 1.0, Gas.Infall } },
				[&Gas](double R, double CosTheta, double Ratio) { return GasModel::Evaluate(Gas, R, CosTheta, Ratio); });
		});
	}

	/** Flujo a 230 GHz: la intensidad está en unidades de 2 nu^2 m_e. */
	double FluxJansky(const FRadioImage& Image, double MassSolar, double DistanceParsec)
	{
		constexpr double IntensityUnit = 9.637e-5;
		const double PixelAngle = Image.PixelWidth() * Kerr::GravitationalRadiusMeters(MassSolar) / (DistanceParsec * MetersPerParsec);
		return Image.Sum() * IntensityUnit * PixelAngle * PixelAngle * JanskyPerCgs;
	}

	FRadioImage Blur(const FRadioImage& Image, double WidthInM)
	{
		const double Sigma = WidthInM / 2.3548 / Image.PixelWidth();
		const int32 Radius = FMath::CeilToInt32(3.0 * Sigma);
		const auto Pass = [&](const FRadioImage& Input, int32 StepX, int32 StepY)
		{
			FRadioImage Output = Input;
			for (int32 Y = 0; Y < Input.Size; ++Y)
			{
				for (int32 X = 0; X < Input.Size; ++X)
				{
					double Sum = 0.0;
					double Total = 0.0;
					for (int32 I = -Radius; I <= Radius; ++I)
					{
						const int32 U = X + I * StepX;
						const int32 V = Y + I * StepY;
						const double Weight = FMath::Exp(-0.5 * I * I / (Sigma * Sigma));
						Total += Weight;
						Sum += U >= 0 && V >= 0 && U < Input.Size && V < Input.Size ? Weight * Input.Pixels[V * Input.Size + U] : 0.0;
					}
					Output.Pixels[Y * Input.Size + X] = Sum / Total;
				}
			}
			return Output;
		};
		return Pass(Pass(Image, 1, 0), 0, 1);
	}

	struct FRing
	{
		double Diameter = 0.0;   // En M.
		double Dispersion = 0.0; // Desviación típica del radio entre su media.
		double Depression = 0.0; // Brillo en el centro entre el medio del anillo.
	};

	/** Como el análisis del EHT: el centro es el que menos dispersa el radio del máximo de brillo. */
	FRing MeasureRing(const FRadioImage& Image)
	{
		constexpr int32 NumAngles = 36;
		const auto Sample = [&Image](const FVector2d& P)
		{
			const double U = FMath::Clamp(P.X / Image.PixelWidth() + 0.5 * Image.Size - 0.5, 0.0, Image.Size - 1.001);
			const double V = FMath::Clamp(P.Y / Image.PixelWidth() + 0.5 * Image.Size - 0.5, 0.0, Image.Size - 1.001);
			const int32 I = int32(U);
			const int32 J = int32(V);
			const auto At = [&Image](int32 A, int32 B) { return Image.Pixels[B * Image.Size + A]; };
			return FMath::Lerp(FMath::Lerp(At(I, J), At(I + 1, J), U - I), FMath::Lerp(At(I, J + 1), At(I + 1, J + 1), U - I), V - J);
		};
		FRing Result;
		Result.Dispersion = UE_DOUBLE_BIG_NUMBER;
		for (double Y = -3.0; Y <= 3.0; Y += 0.5)
		{
			for (double X = -3.0; X <= 3.0; X += 0.5)
			{
				const FVector2d Center(X, Y);
				double Sum = 0.0;
				double SumSquares = 0.0;
				double Brightness = 0.0;
				for (int32 K = 0; K < NumAngles; ++K)
				{
					const double Angle = UE_DOUBLE_TWO_PI * K / NumAngles;
					const FVector2d Direction(FMath::Cos(Angle), FMath::Sin(Angle));
					double Best = -1.0;
					double BestRadius = 0.0;
					for (double Radius = 0.0; Radius < 12.0; Radius += 0.1)
					{
						const double Value = Sample(Center + Direction * Radius);
						if (Value > Best) { Best = Value; BestRadius = Radius; }
					}
					Sum += BestRadius;
					SumSquares += BestRadius * BestRadius;
					Brightness += Best;
				}
				const double Mean = FMath::Max(Sum / NumAngles, 1e-6);
				const double Dispersion = FMath::Sqrt(FMath::Max(SumSquares / NumAngles - Mean * Mean, 0.0)) / Mean;
				if (Dispersion < Result.Dispersion)
				{
					Result = { 2.0 * Mean, Dispersion, Sample(Center) * NumAngles / Brightness };
				}
			}
		}
		return Result;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGasTransportTest, "BlackHole.Gas.TransportePublicado", GasTestFlags)
bool FGasTransportTest::RunTest(const FString& Parameters)
{
	// Problema de verificación de los códigos del EHT: Gold et al. (2020), ApJ 897, 148.
	struct FCase { double Absorption, Alpha, Height, Momentum, Spin, Flux; };
	const FCase Cases[] = {
		{ 0.0, -3.0, 0.0, 0.0, 0.9, 1.6465 },
		{ 0.0, -2.0, 0.0, 1.0, 0.0, 1.4360 },
		{ 0.0, 0.0, 10.0 / 3.0, 1.0, 0.9, 0.4418 },
		{ 1.0e5, 0.0, 10.0 / 3.0, 1.0, 0.9, 0.2710 },
		{ 1.0e6, 0.0, 100.0 / 3.0, 1.0, 0.9, 0.0255 },
	};
	constexpr double Mass = 4.063e6;
	constexpr double Distance = 7778.0;
	constexpr double Density = 3.0e-18;
	const double Length = Kerr::GravitationalRadiusMeters(Mass) * CentimetersPerMeter;
	for (int32 I = 0; I < UE_ARRAY_COUNT(Cases); ++I)
	{
		const FCase& C = Cases[I];
		const FRadioImage Image = Render(96, 30.0, C.Spin, 60.0, [&](const KerrGeodesic::FState& State, double LocalEnergy)
		{
			return GasModel::Integrate({ State, LocalEnergy, C.Spin, 0.04, 150.0, { C.Momentum, 0.0 } }, [&](double R, double CosTheta, double Ratio)
			{
				const double N = Density * Length * FMath::Exp(-0.5 * (FMath::Square(R / 10.0) + FMath::Square(C.Height * CosTheta)));
				return GasModel::FSample{ N * FMath::Pow(Ratio, -C.Alpha), C.Absorption * N * FMath::Pow(Ratio, -2.5 - C.Alpha) };
			});
		});
		const double PixelAngle = Image.PixelWidth() * Kerr::GravitationalRadiusMeters(Mass) / (Distance * MetersPerParsec);
		const double Flux = Image.Sum() * PixelAngle * PixelAngle * JanskyPerCgs;
		AddInfo(FString::Printf(TEXT("Caso %d: %.4f Jy (publicado %.4f)"), I + 1, Flux, C.Flux));
		TestEqual(FString::Printf(TEXT("Flujo del caso %d"), I + 1), Flux / C.Flux, 1.0, 0.02);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGasInfallTest, "BlackHole.Gas.Caida", GasTestFlags)
bool FGasInfallTest::RunTest(const FString& Parameters)
{
	// Fotón radial saliente de gas en caída libre radial, sin espín: E = 1 / (1 - sqrt(2 / r)).
	const FVector3d Outward(1.0, 0.0, 0.0);
	const KerrGeodesic::FTetrad Tetrad = KerrGeodesic::MakeStaticTetrad(
		Outward * 50.0, -Outward, FVector3d(0.0, 1.0, 0.0), FVector3d(0.0, 0.0, 1.0), 0.0);
	KerrGeodesic::FState State = KerrGeodesic::MakeRay(Tetrad, FVector3d(1.0, 0.0, 0.0));
	for (int32 I = 0; I < 60; ++I)
	{
		State = KerrGeodesic::Step(State, 0.0, 0.05);
		const double R = KerrGeodesic::Radius(State.X, 0.0);
		TestEqual(FString::Printf(TEXT("Caída libre en r = %.2f"), R),
			GasModel::EmittedEnergy(State, 0.0, { 0.0, 1.0 }) * (1.0 - FMath::Sqrt(2.0 / R)), 1.0, 1e-6);
		TestEqual(FString::Printf(TEXT("En reposo en r = %.2f"), R),
			GasModel::EmittedEnergy(State, 0.0, { 0.0, 0.0 }) * FMath::Sqrt(1.0 - 2.0 / R), 1.0, 1e-6);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGasImageTest, "BlackHole.Gas.ImagenesDelEHT", GasTestFlags)
bool FGasImageTest::RunTest(const FString& Parameters)
{
	// Diámetro del anillo y su error: EHT (2019, artículo I) y EHT (2022, artículo I). Flujo compacto a 230 GHz.
	struct FObject { const TCHAR* Preset; double Distance, Flux, Diameter, Error; };
	const FObject Objects[] = { { TEXT("m87"), 16.8e6, 0.5, 42.0, 3.0 }, { TEXT("sgra"), 8277.0, 2.4, 51.8, 2.3 } };
	for (const FObject& O : Objects)
	{
		const FBlackHolePreset* Preset = BlackHolePresets::Find(O.Preset);
		if (!TestNotNull(O.Preset, Preset))
		{
			continue;
		}
		const GasModel::FGas Gas = GasModel::MakeGas(Preset->Params);
		const double Angle = Kerr::GravitationalRadiusMeters(Gas.MassSolar) / (O.Distance * MetersPerParsec) * MicroarcsecondsPerRadian;
		const FRadioImage Image = RenderGas(Gas, Preset->Inclination, 96, 40.0);
		const double Flux = FluxJansky(Image, Gas.MassSolar, O.Distance);
		const FRing Ring = MeasureRing(Blur(Image, Preset->Params.BeamWidth));
		AddInfo(FString::Printf(TEXT("%s: %.2f Jy, anillo %.1f uas, dispersion %.2f, centro %.2f"), O.Preset, Flux,
			Ring.Diameter * Angle, Ring.Dispersion, Ring.Depression));
		TestEqual(FString(O.Preset) + TEXT(": flujo observado"), Flux / O.Flux, 1.0, 0.15);
		TestEqual(FString(O.Preset) + TEXT(": diámetro del anillo"), Ring.Diameter * Angle, O.Diameter, O.Error);
		TestTrue(FString(O.Preset) + TEXT(": el centro es oscuro"), Ring.Depression < 0.5);
		TestEqual(FString(O.Preset) + TEXT(": haz de 20 microsegundos"), Preset->Params.BeamWidth * Angle, 20.0, 0.5);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGasAbsorbedTest, "BlackHole.Gas.Tenue", GasTestFlags)
bool FGasAbsorbedTest::RunTest(const FString& Parameters)
{
	for (double Depth = 1.0e-12; Depth < 20.0; Depth *= 1.7)
	{
		const double Exact = -std::expm1(-double(float(Depth)));
		TestEqual(FString::Printf(TEXT("Profundidad óptica %g"), Depth), GasModel::Absorbed(float(Depth)) / Exact, 1.0, 1e-5);
	}
	return true;
}
