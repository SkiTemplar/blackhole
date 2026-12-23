#include "Blackbody.h"

#include <cmath>

namespace
{
	/** Lóbulo gaussiano asimétrico de Wyman, Sloan y Shirley (2013). */
	double Lobe(double Lambda, double Mean, double SigmaLow, double SigmaHigh)
	{
		const double T = (Lambda - Mean) / (Lambda < Mean ? SigmaLow : SigmaHigh);
		return FMath::Exp(-0.5 * T * T);
	}

	FVector3d ColorMatching(double Nm)
	{
		return FVector3d(
			1.056 * Lobe(Nm, 599.8, 37.9, 31.0) + 0.362 * Lobe(Nm, 442.0, 16.0, 26.7) - 0.065 * Lobe(Nm, 501.1, 20.4, 26.2),
			0.821 * Lobe(Nm, 568.8, 46.9, 40.5) + 0.286 * Lobe(Nm, 530.9, 16.3, 31.1),
			1.217 * Lobe(Nm, 437.0, 11.8, 36.0) + 0.681 * Lobe(Nm, 459.0, 26.0, 13.8));
	}

	constexpr double SecondRadiation = 1.438776877e7; // h c / k en nm K
	constexpr double ReferenceNm = 560.0;

	/** XYZ del cuerpo negro dividido entre exp(-ReferenceExponent), para no perder precisión en frío. */
	FVector3d ScaledXyz(double Temperature)
	{
		// El ajuste de Wyman deja de ser válido (vira a verde) más allá de 700 nm.
		constexpr double StepNm = 5.0;
		const double RefExponent = SecondRadiation / (ReferenceNm * Temperature);
		FVector3d Xyz = FVector3d::ZeroVector;
		for (double Nm = 380.0; Nm <= 700.0; Nm += StepNm)
		{
			const double Exponent = SecondRadiation / (Nm * Temperature);
			const double Planck = FMath::Pow(ReferenceNm / Nm, 5.0)
				* FMath::Exp(RefExponent - Exponent) / (-std::expm1(-Exponent));
			Xyz += ColorMatching(Nm) * (Planck * StepNm);
		}
		return Xyz;
	}
}

namespace Blackbody
{
	FVector4f Evaluate(double Temperature)
	{
		const FVector3d Xyz = ScaledXyz(FMath::Max(Temperature, MinVisibleTemperature));
		FVector3d Rgb(
			3.2404542 * Xyz.X - 1.5371385 * Xyz.Y - 0.4985314 * Xyz.Z,
			-0.9692660 * Xyz.X + 1.8760108 * Xyz.Y + 0.0415560 * Xyz.Z,
			0.0556434 * Xyz.X - 0.2040259 * Xyz.Y + 1.0572252 * Xyz.Z);
		Rgb = FVector3d(FMath::Max(Rgb.X, 0.0), FMath::Max(Rgb.Y, 0.0), FMath::Max(Rgb.Z, 0.0));
		Rgb /= 0.2126729 * Rgb.X + 0.7151522 * Rgb.Y + 0.0721750 * Rgb.Z;

		const double LogLuminance = FMath::Loge(ScaledXyz(Temperature).Y) - SecondRadiation / (ReferenceNm * Temperature);
		return FVector4f(float(Rgb.X), float(Rgb.Y), float(Rgb.Z), float(LogLuminance));
	}

	double LuminanceInSuns(double Temperature)
	{
		return FMath::Exp(double(Evaluate(Temperature).W) - double(Evaluate(SunTemperature).W));
	}

	const TArray<FVector4f>& GetTable()
	{
		static const TArray<FVector4f> Table = []
		{
			TArray<FVector4f> Result;
			Result.Reserve(TableSize);
			const double LogRange = FMath::Loge(MaxTemperature / MinTemperature);
			for (int32 I = 0; I < TableSize; ++I)
			{
				Result.Add(Evaluate(MinTemperature * FMath::Exp(LogRange * I / (TableSize - 1))));
			}
			return Result;
		}();
		return Table;
	}
}
