#include "BlackHoleParams.h"

#include "KerrPhysics.h"

FBlackHoleParams FBlackHoleParams::Sanitized() const
{
	FBlackHoleParams Result = *this;
	Result.Spin = FMath::Clamp(Spin, -Kerr::MaxSpin, Kerr::MaxSpin);
	Result.MassSolar = FMath::Clamp(MassSolar, 1.0, 1.0e11);
	Result.EddingtonRatio = FMath::Clamp(EddingtonRatio, 1.0e-8, 1.0);
	Result.DiskOuterRadius = FMath::Clamp(DiskOuterRadius, 10.0, 100.0);
	Result.TimeRate = FMath::Clamp(TimeRate, 0.0, 50.0);
	Result.Turbulence = FMath::Clamp(Turbulence, 0.0, 1.0);
	Result.DiskDetail = FMath::Clamp(DiskDetail, 0.0, 1.0);
	Result.ExposureEV = FMath::Clamp(ExposureEV, -10.0, 10.0);
	Result.BloomStrength = FMath::Clamp(BloomStrength, 0.0, 3.0);
	Result.Grading = FMath::Clamp(Grading, 0.0, 1.0);
	Result.Grain = FMath::Clamp(Grain, 0.0, 1.0);
	Result.StepScale = FMath::Clamp(StepScale, 0.02, 0.25);
	Result.MaxSteps = FMath::Clamp(MaxSteps, 50, 2000);
	return Result;
}

FBlackHoleParams FBlackHoleParams::Effective() const
{
	FBlackHoleParams Result = *this;
	if (bScientific || bSilhouette)
	{
		Result.Turbulence = 0.0;
		Result.DiskDetail = 0.0;
		Result.bAutoExposure = false;
		Result.BloomStrength = 0.0;
		Result.Grading = 0.0;
		Result.Grain = 0.0;
	}
	return Result;
}

FBlackHoleParams FBlackHoleParams::TraceKey() const
{
	const FBlackHoleParams Defaults;
	FBlackHoleParams Result = *this;
	Result.bScientific = Defaults.bScientific;
	Result.ExposureEV = Defaults.ExposureEV;
	Result.bAutoExposure = Defaults.bAutoExposure;
	Result.BloomStrength = Defaults.BloomStrength;
	Result.Grading = Defaults.Grading;
	Result.Grain = Defaults.Grain;
	return Result;
}
