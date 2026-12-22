#pragma once

#include "CoreMinimal.h"

/** Parámetros del visualizador. Las longitudes van en unidades de G M / c^2. */
struct FBlackHoleParams
{
	double Spin = 0.9;
	double MassSolar = 6.5e9;       // Del orden de M87*.
	double EddingtonRatio = 1.0e-4;
	double DiskOuterRadius = 18.0;
	double TimeRate = 4.0;          // Unidades de G M / c^3 por segundo real.
	double Turbulence = 0.35;       // Modulación ilustrativa de la temperatura; 0 = disco analítico.
	double ExposureEV = 0.0;
	double StepScale = 0.08;        // Longitud del paso RK4 en fracciones del radio.
	int32 MaxSteps = 600;
	bool bShowDisk = true;
	bool bFrequencyShift = true;    // Doppler y desplazamiento gravitatorio.
	bool bShowSky = true;
	bool bSilhouette = false;       // Blanco = el rayo escapa; negro = cae. Para validar la sombra.

	bool operator==(const FBlackHoleParams&) const = default;

	/** Copia con cada valor recortado a su intervalo admisible. */
	BLACKHOLERENDER_API FBlackHoleParams Sanitized() const;
};
