#pragma once

#include "CoreMinimal.h"

/** Paso entre el mundo de Unreal (levógiro, en cm) y los ejes físicos (dextrógiros, en G M / c^2). */
namespace BlackHoleCoordinates
{
	inline constexpr double UnrealUnitsPerM = 100.0;

	inline FVector3d DirectionToPhysical(const FVector& V)
	{
		return FVector3d(V.X, -V.Y, V.Z);
	}

	inline FVector3d PositionToPhysical(const FVector& V)
	{
		return DirectionToPhysical(V) / UnrealUnitsPerM;
	}

	inline FVector PositionToUnreal(const FVector3d& X)
	{
		return FVector(X.X, -X.Y, X.Z) * UnrealUnitsPerM;
	}
}
