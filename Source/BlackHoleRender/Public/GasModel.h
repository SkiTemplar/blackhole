#pragma once

#include "CoreMinimal.h"
#include "KerrGeodesic.h"

struct FBlackHoleParams;

/**
 * Gas caliente, grueso y translúcido, como el de M87* y Sgr A*, visto a 230 GHz (la frecuencia del EHT).
 * Réplica en doble precisión de Shaders/BlackHoleGas.ush: cualquier cambio debe hacerse en ambos.
 *
 * Densidad y temperatura: leyes de potencias de Broderick y Loeb (2006). Emisión: sincrotrón térmica de
 * Mahadevan et al. (1996); absorción por la ley de Kirchhoff. Velocidad: el giro de Gold et al. (2020) más caída.
 * La intensidad se mide como temperatura de brillo entre la masa del electrón, k T / (m c^2).
 */
namespace GasModel
{
	struct FGas
	{
		double Spin = 0.0;
		double MassSolar = 1.0;
		double Density = 1.0e6;   // Electrones por cm^3 en el ecuador, a r = 2 M.
		double Thickness = 0.5;   // Anchura en cos(theta) de la distribución vertical.
		double OuterRadius = 40.0;
		double Temperature = 1.7e11; // De los electrones, en kelvin, a r = 2 M.
		double Beta = 10.0;          // Presión del gas entre la magnética: cuanto menor, más campo.
		double Infall = 1.0;
	};

	/** Factores que no dependen del punto; son los que recibe el shader. */
	struct FScales
	{
		double Temperature = 0.0;
		double Opacity = 0.0;
		double Field = 0.0;
	};

	/** Lo que emite y absorbe un punto en el sistema del gas. */
	struct FSample
	{
		double Emission = 0.0; // Por unidad de longitud M.
		double Opacity = 0.0;  // Absorción por unidad de longitud M.
	};

	BLACKHOLERENDER_API FGas MakeGas(const FBlackHoleParams& Params);

	BLACKHOLERENDER_API FScales MakeScales(const FGas& Gas);

	/** FrequencyRatio: frecuencia en el sistema del gas entre la observada. */
	BLACKHOLERENDER_API FSample Evaluate(const FGas& Gas, double R, double CosTheta, double FrequencyRatio);

	/** Movimiento del gas. */
	struct FFlow
	{
		double Momentum = 1.0; // Factor sobre el momento angular; 0 = observadores de momento nulo.
		double Infall = 0.0;   // 0 = solo gira; 1 = además cae como si viniera en reposo del infinito.
	};

	/** Energía que mide el gas, con E = 1 en el infinito, para el fotón real cuyo rayo trazado es State. */
	BLACKHOLERENDER_API double EmittedEnergy(const KerrGeodesic::FState& State, double Spin, const FFlow& Flow);

	/** Réplica exacta de GasAbsorbed: 1 - exp(-Depth) en simple precisión, también con el gas tenue. */
	BLACKHOLERENDER_API float Absorbed(float Depth);

	/** Intensidad típica del anillo: la que se pinta como 1. */
	BLACKHOLERENDER_API double ReferenceIntensity(const FGas& Gas);

	/** Rayo que hay que integrar. LocalEnergy es la energía que mide la cámara con E = 1. */
	struct FRay
	{
		KerrGeodesic::FState State;
		double LocalEnergy = 1.0;
		double Spin = 0.0;
		double StepScale = 0.08;
		double OuterRadius = 40.0;
		FFlow Flow;
	};

	/** Transporte de la radiación con emisión y absorción cualesquiera: (r, cos(theta), razón de frecuencias). */
	BLACKHOLERENDER_API double Integrate(const FRay& Ray, TFunctionRef<FSample(double, double, double)> Sampler);
}
