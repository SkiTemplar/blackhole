#pragma once

#include "BlackHoleParams.h"
#include "CoreMinimal.h"

/** Punto de partida con nombre: parámetros y encuadre. */
struct FBlackHolePreset
{
	FString Id;   // Para la consola.
	FString Name;
	FString Note; // Qué representa y en qué se aparta de la realidad.
	FBlackHoleParams Params;
	double Distance = 65.0;
	double Inclination = 80.0;
	double FieldOfView = 50.0;
	bool bCinematic = false; // Su acabado es parte de la propuesta: sale del modo científico.
};

namespace BlackHolePresets
{
	BLACKHOLE_API const TArray<FBlackHolePreset>& All();

	/** nullptr si no existe. */
	BLACKHOLE_API const FBlackHolePreset* Find(const FString& Id);

	/** Parámetros resultantes: conserva la precisión del trazado, el brillo real y el modo científico, salvo en el de cine. */
	BLACKHOLE_API FBlackHoleParams Apply(const FBlackHoleParams& Current, const FBlackHolePreset& Preset);
}
