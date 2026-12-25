#include "BlackHoleParams.h"

#include "KerrPhysics.h"

FBlackHoleParams FBlackHoleParams::Sanitized() const
{
	FBlackHoleParams Result = *this;
	Result.Spin = FMath::Clamp(Spin, -Kerr::MaxSpin, Kerr::MaxSpin);
	Result.MassSolar = FMath::Clamp(MassSolar, 1.0, 1.0e11);
	Result.EddingtonRatio = FMath::Clamp(EddingtonRatio, MinEddingtonRatio, 1.0);
	Result.DiskOuterRadius = FMath::Clamp(DiskOuterRadius, 10.0, 100.0);
	Result.TimeRate = FMath::Clamp(TimeRate, 0.0, 50.0);
	Result.Turbulence = FMath::Clamp(Turbulence, 0.0, 1.0);
	Result.DiskDetail = FMath::Clamp(DiskDetail, 0.0, 1.0);
	Result.ExposureEV = FMath::Clamp(ExposureEV, -10.0, 10.0);
	Result.FilterDecades = FMath::Clamp(FilterDecades, 0.0, MaxFilterDecades);
	Result.BloomStrength = FMath::Clamp(BloomStrength, 0.0, 3.0);
	Result.Grading = FMath::Clamp(Grading, 0.0, 1.0);
	Result.Grain = FMath::Clamp(Grain, 0.0, 1.0);
	Result.JetStrength = FMath::Clamp(JetStrength, 0.0, 1.0);
	Result.SkyYaw = FMath::Clamp(SkyYaw, -180.0, 180.0);
	Result.GasDensity = FMath::Clamp(GasDensity, MinGasDensity, MaxGasDensity);
	Result.GasThickness = FMath::Clamp(GasThickness, 0.1, 1.5);
	Result.GasTemperature = FMath::Clamp(GasTemperature, MinGasTemperature, MaxGasTemperature);
	Result.GasBeta = FMath::Clamp(GasBeta, 0.01, 1000.0);
	Result.BeamWidth = FMath::Clamp(BeamWidth, 0.5, 15.0);
	Result.StepScale = FMath::Clamp(StepScale, 0.02, 0.25);
	Result.MaxSteps = FMath::Clamp(MaxSteps, 50, 2000);
	return Result;
}

FBlackHoleParams FBlackHoleParams::Effective() const
{
	FBlackHoleParams Result = *this;
	Result.bTelescopeView = bTelescopeView && bThickGas && !bSilhouette;
	if (bThickGas)
	{
		Result.bRealBrightness = false; // Brilla en radio: a simple vista no se vería.
	}
	if (Result.bTelescopeView)
	{
		Result.bShowSky = false;
		Result.bAutoExposure = false;
		Result.BloomStrength = 0.0;
		Result.Grading = 0.0;
		Result.Grain = 0.0;
		Result.JetStrength = 0.0;
	}
	if (Result.bRealBrightness)
	{
		Result.bAutoExposure = false;
	}
	if (bScientific || bSilhouette)
	{
		Result.Turbulence = 0.0;
		Result.DiskDetail = 0.0;
		Result.bAutoExposure = false;
		Result.BloomStrength = 0.0;
		Result.Grading = 0.0;
		Result.Grain = 0.0;
		Result.JetStrength = 0.0;
	}
	return Result;
}

FBlackHoleParams FBlackHoleParams::ForFilm() const
{
	FBlackHoleParams Result = Effective();
	Result.TimeRate = 0.0;
	Result.bAutoExposure = false;
	return Result;
}

double FBlackHoleParams::DiskOpacity() const
{
	constexpr double OpaqueRatio = 1.0e-8;
	return bScientific || bSilhouette
		? 1.0
		: FMath::SmoothStep(FMath::LogX(10.0, MinEddingtonRatio), FMath::LogX(10.0, OpaqueRatio), FMath::LogX(10.0, EddingtonRatio));
}

bool FBlackHoleParams::IsAnimated() const
{
	// Los filamentos son del disco fino, que sin apenas gas es transparente; el gas grueso solo tiene turbulencia.
	constexpr double MinVisibleOpacity = 1.0e-3; // Por el redondeo, sin gas no sale cero exacto.
	const bool bDiskMoves = bThickGas ? Turbulence > 0.0 : DiskOpacity() > MinVisibleOpacity && (Turbulence > 0.0 || DiskDetail > 0.0);
	return !bSilhouette && TimeRate > 0.0 && ((bShowDisk && bDiskMoves) || JetStrength > 0.0);
}

FBlackHoleParams FBlackHoleParams::TraceKey() const
{
	const FBlackHoleParams Defaults;
	FBlackHoleParams Result = *this;
	Result.ExposureEV = Defaults.ExposureEV;
	Result.bAutoExposure = Defaults.bAutoExposure;
	Result.BloomStrength = Defaults.BloomStrength;
	Result.Grading = Defaults.Grading;
	Result.Grain = Defaults.Grain;
	Result.bTelescopeView = Defaults.bTelescopeView;
	Result.BeamWidth = Defaults.BeamWidth;
	Result.bCameraTravels = Defaults.bCameraTravels;
	return Result;
}
