#pragma once

#include "CoreMinimal.h"

/** Estrella del catálogo. La disposición coincide con FSkyStar en Shaders/BlackHoleSky.ush. */
struct FSkyStar
{
	FVector3f Direction = FVector3f::ZeroVector; // Unitaria, en coordenadas galácticas.
	float Magnitude = 0.0f;
	float Temperature = 0.0f;
	FVector3f Padding = FVector3f::ZeroVector;
};
static_assert(sizeof(FSkyStar) == 32);

/** Estrellas agrupadas por celdas de un cubo; una estrella cercana a un borde está en todas las que toca. */
struct FSkyGrid
{
	TArray<uint32> Offsets; // NumCells + 1 posiciones en Stars.
	TArray<FSkyStar> Stars;
};

/** Cielo real visto desde la Tierra: mapa de la Vía Láctea y catálogo Hipparcos. Ver Tools/generar_cielo.py. */
struct FSkyData
{
	FIntPoint MapSize = FIntPoint::ZeroValue;
	TArray<TArray64<FColor>> MapMips; // sRGB, proyección cilíndrica equidistante.
	FSkyGrid Grid;
};

namespace SkyCatalog
{
	inline constexpr int32 FaceCells = 64; // Igual que en BlackHoleSky.ush.
	inline constexpr int32 NumCells = 6 * FaceCells * FaceCells;
	/** Radio angular hasta el que se dibuja una estrella; menor que cualquier celda. */
	inline constexpr float StarRadius = 0.0035f;

	/** Ejes galácticos en coordenadas físicas. */
	struct FAxes
	{
		FVector3d Center;   // Hacia el centro de la galaxia.
		FVector3d Rotation; // Longitud galáctica de 90 grados.
		FVector3d Pole;
	};

	BLACKHOLERENDER_API int32 CellIndex(const FVector3f& Direction);
	BLACKHOLERENDER_API FSkyGrid BuildGrid(TConstArrayView<FSkyStar> Stars);

	/** Orientación artística del cielo respecto al disco, girada YawDegrees alrededor del eje de giro. */
	BLACKHOLERENDER_API FAxes MakeAxes(double YawDegrees);

	/** Vacío si el fichero no existe o está dañado. */
	BLACKHOLERENDER_API TArray<FSkyStar> LoadStars();

	/** Nulo, con un error en el registro, si faltan los datos. */
	BLACKHOLERENDER_API TSharedPtr<const FSkyData, ESPMode::ThreadSafe> Load();
}
