#pragma once

#include "CoreMinimal.h"

/**
 * Integrador de geodésicas nulas de Kerr en coordenadas cartesianas de Kerr-Schild
 * entrantes, en doble precisión. Es la referencia del shader Shaders/KerrGeodesic.ush,
 * que usa las mismas ecuaciones en simple precisión.
 *
 * Trazado hacia atrás: el fotón que llega a la cámara se sigue en el tiempo invertido,
 * que es otro Kerr con el espín cambiado de signo. Por eso TraceSpin = -A: así el rayo
 * cruza el horizonte sin divergencias. El momento Q es covariante, con Q_t = -1.
 */
namespace KerrGeodesic
{
	struct FState
	{
		FVector3d X = FVector3d::ZeroVector;
		FVector3d Q = FVector3d::ZeroVector;
	};

	struct FDerivative
	{
		FVector3d DX = FVector3d::ZeroVector;
		FVector3d DQ = FVector3d::ZeroVector;
	};

	enum class EOutcome : uint8
	{
		Captured,
		Escaped,
		StepLimit
	};

	/** Covectores (t, x, y, z) de la tétrada de un observador. */
	struct FTetrad
	{
		FVector4d Time;
		FVector4d Forward;
		FVector4d Right;
		FVector4d Up;
		FVector3d Position; // En Kerr-Schild.
	};

	/** Radio de Boyer-Lindquist del punto X. */
	BLACKHOLERENDER_API double Radius(const FVector3d& X, double TraceSpin);

	BLACKHOLERENDER_API FDerivative Derivative(const FState& State, double TraceSpin);

	/** Paso RK4 cuya longitud es StepScale veces el radio. */
	BLACKHOLERENDER_API FState Step(const FState& State, double TraceSpin, double StepScale);

	/**
	 * Longitud máxima del primer paso de un rayo que sale de R, y su crecimiento en cada paso siguiente. Cerca
	 * del horizonte, un paso proporcional al radio saltaría por encima de él y el rayo que escapa se perdería.
	 */
	BLACKHOLERENDER_API double StartStepLength(double R, double Spin);
	inline constexpr double StartStepGrowth = 1.05;

	/** Hamiltoniano g^{mu nu} Q_mu Q_nu / 2; debe ser 0 en una geodésica nula. */
	BLACKHOLERENDER_API double Hamiltonian(const FState& State, double TraceSpin);

	/** Momento angular axial, con E = 1. */
	BLACKHOLERENDER_API double AngularMomentum(const FState& State);

	/** Constante de Carter, con E = 1. */
	BLACKHOLERENDER_API double CarterConstant(const FState& State, double TraceSpin);

	/**
	 * Energía, con E = 1 en el infinito, que mide el gas del disco para el fotón real cuyo rayo
	 * trazado es State. El punto debe estar en el ecuador. Spin es el del agujero, no TraceSpin.
	 */
	BLACKHOLERENDER_API double DiskEmittedEnergy(const FState& State, double Spin);

	/** Coseno, en el sistema del gas, entre ese fotón y la normal del disco. */
	BLACKHOLERENDER_API double DiskEmissionCosine(const FState& State, double Spin);

	/** Velocidad coordenada (Kerr-Schild) del gas de los chorros, paralela al eje y hacia fuera. */
	inline constexpr double JetSpeed = 0.9;

	/** Como DiskEmittedEnergy, para el gas de los chorros; vale en cualquier punto fuera del horizonte. */
	BLACKHOLERENDER_API double JetEmittedEnergy(const FState& State, double TraceSpin);

	/** Avanza State hasta que cae por el horizonte o supera EscapeRadius alejándose. */
	BLACKHOLERENDER_API EOutcome Trace(FState& State, double TraceSpin, double StepScale, double EscapeRadius, int32 MaxSteps);

	/**
	 * Tétrada de un observador estático. Position y los ejes se dan en coordenadas
	 * esféricas de Boyer-Lindquist dibujadas como cartesianas; exige estar fuera de
	 * la ergosfera (basta con r > 2).
	 */
	BLACKHOLERENDER_API FTetrad MakeStaticTetrad(const FVector3d& Position, const FVector3d& Forward,
		const FVector3d& Right, const FVector3d& Up, double TraceSpin);

	/**
	 * Como MakeStaticTetrad, para el observador de momento angular nulo (Bardeen et al., 1972), al que el giro
	 * del agujero arrastra: existe en todo el exterior, también en la ergosfera.
	 */
	BLACKHOLERENDER_API FTetrad MakeZeroMomentumTetrad(const FVector3d& Position, const FVector3d& Forward,
		const FVector3d& Right, const FVector3d& Up, double TraceSpin);

	/** Transformación de Lorentz pura, sin rotación. Velocity va en los ejes de Tetrad y en el tiempo del trazado. */
	BLACKHOLERENDER_API FTetrad Boost(const FTetrad& Tetrad, const FVector3d& Velocity);

	/** Falso si el fotón tendría energía no positiva en el infinito, solo posible en la ergosfera: MakeRay no vale para él. */
	BLACKHOLERENDER_API bool HasPositiveEnergy(const FTetrad& Tetrad, const FVector3d& LocalDirection);

	/** Rayo con Q_t = -1 en la dirección local (unitaria) dada por sus componentes en la tétrada. */
	BLACKHOLERENDER_API FState MakeRay(const FTetrad& Tetrad, const FVector3d& LocalDirection);
}
