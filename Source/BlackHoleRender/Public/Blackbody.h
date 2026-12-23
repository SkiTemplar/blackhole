#pragma once

#include "CoreMinimal.h"

/** Color de cuerpo negro integrando la ley de Planck con las funciones CIE 1931. */
namespace Blackbody
{
	inline constexpr double MinTemperature = 50.0;
	/** Por debajo casi todo es infrarrojo: el tono se congela en rojo y no se compensa la exposición. */
	inline constexpr double MinVisibleTemperature = 1000.0;
	inline constexpr double MaxTemperature = 1.0e9;
	inline constexpr int32 TableSize = 1024;

	/**
	 * RGB lineal (primarias sRGB, recortado a gama y con luminancia 1) en XYZ
	 * y logaritmo natural de la luminancia visible en W.
	 */
	BLACKHOLERENDER_API FVector4f Evaluate(double TemperatureKelvin);

	inline constexpr double SunTemperature = 5772.0;

	/** Luminancia visible de un cuerpo negro respecto a la de la superficie del Sol. */
	BLACKHOLERENDER_API double LuminanceInSuns(double TemperatureKelvin);

	/** Tabla uniforme en el logaritmo de la temperatura, para el shader. */
	BLACKHOLERENDER_API const TArray<FVector4f>& GetTable();
}
