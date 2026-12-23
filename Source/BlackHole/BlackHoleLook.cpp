#include "BlackHoleLook.h"

#include "BlackHoleParams.h"
#include "Engine/Scene.h"

namespace
{
	constexpr float DiagramBloom = 0.5f;
	constexpr float DefaultBloomSize = 4.0f; // El valor de fábrica de Unreal.
	constexpr float WideBloomSize = 7.0f;
	constexpr float AutoExposureRange = 1.5f; // EV que la adaptación puede apartarse de la exposición fija.
	// Se mide sobre lo más brillante de la imagen, que es el disco, y no sobre el fondo negro.
	constexpr float MeteringLowPercent = 80.0f;
	constexpr float MeteringHighPercent = 97.0f;
}

void ApplyBlackHoleLook(FPostProcessSettings& Settings, const FBlackHoleParams& Params, bool bDiagram)
{
	const bool bAutomatic = Params.bAutoExposure && !bDiagram;
	Settings.bOverride_AutoExposureMethod = true;
	Settings.AutoExposureMethod = bAutomatic ? AEM_Histogram : AEM_Manual;
	Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Settings.AutoExposureApplyPhysicalCameraExposure = false;
	Settings.bOverride_AutoExposureBias = true;
	Settings.AutoExposureBias = bDiagram ? 0.0f : float(Params.ExposureEV);
	Settings.bOverride_AutoExposureMinBrightness = true;
	Settings.AutoExposureMinBrightness = -AutoExposureRange;
	Settings.bOverride_AutoExposureMaxBrightness = true;
	Settings.AutoExposureMaxBrightness = AutoExposureRange;
	Settings.bOverride_AutoExposureLowPercent = true;
	Settings.AutoExposureLowPercent = MeteringLowPercent;
	Settings.bOverride_AutoExposureHighPercent = true;
	Settings.AutoExposureHighPercent = MeteringHighPercent;

	Settings.bOverride_BloomIntensity = true;
	Settings.BloomIntensity = bDiagram ? DiagramBloom : float(Params.BloomStrength);
	Settings.bOverride_BloomSizeScale = true;
	Settings.BloomSizeScale = bDiagram ? DefaultBloomSize : WideBloomSize;
	Settings.bOverride_VignetteIntensity = true;
	Settings.VignetteIntensity = 0.0f; // La viñeta forma parte de la gradación.
}
