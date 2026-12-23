#pragma once

#include "CoreMinimal.h"

struct FBlackHoleParams;
struct FPostProcessSettings;

/**
 * Traduce el acabado a los ajustes de posproceso de la cámara: exposición y resplandor.
 * La gradación y el grano los pone BlackHoleComposite.usf. Params debe venir de Effective().
 */
BLACKHOLE_API void ApplyBlackHoleLook(FPostProcessSettings& Settings, const FBlackHoleParams& Params, bool bDiagram);
