#pragma once

#include "CoreMinimal.h"
#include "KerrGeodesic.h"

/** Cómo se mueve la cámara. Los dos movimientos son geodésicas: caída libre, sin motores. */
enum class ECameraMotion : uint8
{
	Still, // Estática respecto al infinito.
	Orbit, // Órbita de radio constante, en el sentido del disco.
	Fall   // Caída con momento angular nulo desde el reposo en el infinito.
};

/**
 * Movimiento de la cámara: su velocidad en cada punto, su avance y la tétrada con la que ve.
 *
 * Las posiciones van en Boyer-Lindquist y las velocidades, en los ejes (r, theta, phi), son las que mide el
 * observador local de momento angular nulo. Son físicas: el trazado va en el tiempo invertido y las usa con
 * el signo cambiado, lo que hace aquí MakeTetrad.
 */
namespace CameraMotion
{
	/** Punto de una órbita de radio constante: cos(theta) = cos(Tilt) cos(Phase). */
	struct FPhase
	{
		double Tilt = UE_DOUBLE_HALF_PI; // Ángulo con el eje de giro en el extremo de la órbita; 90 grados = ecuatorial.
		double Phase = 0.0;              // Desde ese extremo.

		double Theta() const { return FMath::Acos(FMath::Cos(Tilt) * FMath::Cos(Phase)); }
		bool operator==(const FPhase&) const = default;
	};

	struct FPoint
	{
		double Radius = 65.0;
		double Phi = 0.0; // En la caída, el de la carta del trazado (Kerr-Schild), que es la que espera MakeTetrad.
		FPhase Phase;
	};

	/**
	 * Menor radio admisible. En órbita, donde la velocidad llega a MaxOrbitSpeed, algo por fuera de la órbita del
	 * fotón. En caída, donde el factor de Lorentz llega a MaxFallGamma, entre 1,03 y 1,27 radios del horizonte: el trazado
	 * hacia atrás no cubre el interior y, más cerca, la simple precisión del shader ya desvía el borde de la sombra.
	 */
	BLACKHOLERENDER_API double MinRadius(ECameraMotion Motion, const FPhase& Phase, double Spin);
	inline constexpr double MaxOrbitSpeed = 0.9;
	inline constexpr double MaxFallGamma = 6.0;
	inline constexpr double MinStillRadius = 2.2; // La ergosfera llega a r = 2.

	/**
	 * Pasos que necesita el trazado. Una órbita a espín casi extremo baja tanto que los rayos que escapan rozan el
	 * horizonte y gastan muchos más: hasta 3122 en el radio mínimo con a = 0,998, frente a los 1300 habituales.
	 */
	BLACKHOLERENDER_API int32 TraceSteps(ECameraMotion Motion, double Radius, const FPhase& Phase, double Spin, int32 MaxSteps);
	inline constexpr double NearHorizonStepFactor = 3.1;

	/** Velocidad en (r, theta, phi), en unidades de c. */
	BLACKHOLERENDER_API FVector3d LocalVelocity(ECameraMotion Motion, double Radius, const FPhase& Phase, double Spin);

	/** Ritmo del reloj de la cámara respecto al de un observador lejano. */
	BLACKHOLERENDER_API double ClockRate(ECameraMotion Motion, double Radius, const FPhase& Phase, double Spin);

	/** Punto tras un tiempo coordenado DeltaTime. La caída se detiene en MinRadius. */
	BLACKHOLERENDER_API FPoint Advance(ECameraMotion Motion, const FPoint& Point, double Spin, double DeltaTime);

	/**
	 * Lo que hay que sumar al tiempo coordenado de la cámara que cae para restarle después el recorrido de la
	 * luz, que el trazado mide en Kerr-Schild. Con la cámara a radio constante solo sería un desfase.
	 */
	BLACKHOLERENDER_API double FallClockOffset(double Radius, double Spin);

	/** Tétrada de la cámara. Position y los ejes, como en KerrGeodesic::MakeStaticTetrad. */
	BLACKHOLERENDER_API KerrGeodesic::FTetrad MakeTetrad(ECameraMotion Motion, const FPhase& Phase, const FVector3d& Position,
		const FVector3d& Forward, const FVector3d& Right, const FVector3d& Up, double Spin);

	/**
	 * Borde analítico de la sombra (Bardeen, 1973) que ve un observador con la velocidad local dada: direcciones
	 * unitarias en sus ejes (r, theta, phi) en las que le llegan los fotones de las órbitas esféricas. No usa el integrador.
	 */
	BLACKHOLERENDER_API TArray<FVector3d> ShadowEdge(double Radius, double Theta, double Spin, const FVector3d& Velocity, int32 NumRadii);
}
