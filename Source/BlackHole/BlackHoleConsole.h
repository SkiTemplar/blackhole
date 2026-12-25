#pragma once

#include "CoreMinimal.h"

namespace BlackHoleConsole
{
	using FCameraValue = TPair<FString, double>;

	/**
	 * Adelanta la inclinación a la distancia, cuyo mínimo depende de ella en órbita. No salta por encima de
	 * «geodesics», que cambia de cámara.
	 */
	BLACKHOLE_API TArray<FCameraValue> SortCameraValues(const TArray<FCameraValue>& Values);
}
