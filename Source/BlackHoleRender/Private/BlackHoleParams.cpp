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
	Result.ExposureEV = FMath::Clamp(ExposureEV, -10.0, 10.0);
	Result.StepScale = FMath::Clamp(StepScale, 0.02, 0.25);
	Result.MaxSteps = FMath::Clamp(MaxSteps, 50, 2000);
	return Result;
}
