#pragma once

#include "CameraMotion.h"
#include "CoreMinimal.h"
#include "KerrGeodesic.h"

/** Abanicos de rayos trazados desde un observador, para dibujarlos en 3D. */
namespace KerrGeodesic
{
	/** Dónde acaba el rayo que se sigue hacia atrás desde el observador. */
	enum class EFate : uint8
	{
		Horizon,
		Disk,
		Sky,
		StepLimit
	};

	struct FPath
	{
		TArray<FVector3d> Points; // Cartesianas de Kerr-Schild.
		EFate Fate = EFate::StepLimit;
	};

	struct FObserver
	{
		/** Coordenadas esféricas de Boyer-Lindquist dibujadas como cartesianas. */
		FVector3d Position = FVector3d(42.0, 0.0, 0.0);
		FVector3d Forward = FVector3d(-1.0, 0.0, 0.0);
		FVector3d Right = FVector3d(0.0, 1.0, 0.0);
		FVector3d Up = FVector3d(0.0, 0.0, 1.0);
		ECameraMotion Motion = ECameraMotion::Still;
		CameraMotion::FPhase Phase;

		bool operator==(const FObserver&) const = default;
	};

	struct FFanSettings
	{
		double Spin = 0.0;              // Espín físico, no el de trazado.
		double DiskOuterRadius = 0.0;   // 0 = sin disco.
		double HalfAngle = 0.3;         // Semiapertura en radianes.
		double Roll = UE_DOUBLE_HALF_PI; // Giro del plano en la imagen: 0 = horizontal.
		int32 NumRays = 41;

		bool operator==(const FFanSettings&) const = default;
	};

	/** Tétrada del observador. Si al cambiar el espín su radio deja de ser admisible, usa el menor que lo es. */
	BLACKHOLERENDER_API FTetrad MakeObserverTetrad(const FObserver& Observer, double Spin);

	/** Sigue un rayo hasta el horizonte, el disco opaco o el radio de escape, guardando sus puntos. */
	BLACKHOLERENDER_API FPath TracePath(FState State, double Spin, double DiskOuterRadius, double EscapeRadius);

	/** Rayos equiespaciados en ángulo a ambos lados del centro de la imagen. */
	BLACKHOLERENDER_API TArray<FPath> TraceFan(const FObserver& Observer, const FFanSettings& Settings);
}
