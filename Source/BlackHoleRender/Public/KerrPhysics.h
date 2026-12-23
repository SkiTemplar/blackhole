#pragma once

#include "CoreMinimal.h"

/**
 * Magnitudes analíticas del espacio-tiempo de Kerr y del disco fino relativista.
 *
 * Unidades geométricas G = c = M = 1 salvo que el nombre indique otra cosa.
 * El espín A va de -1 a 1: el disco gira siempre en sentido +phi, así que A < 0
 * describe un disco retrógrado.
 */
namespace Kerr
{
	inline constexpr double MaxSpin = 0.998; // Límite de Thorne (1974).

	/** Radio del horizonte de sucesos exterior. */
	BLACKHOLERENDER_API double HorizonRadius(double A);

	/** Última órbita circular estable en el sentido de giro del disco. */
	BLACKHOLERENDER_API double IscoRadius(double A);

	/** Órbita circular ecuatorial del fotón que gira en sentido +phi. */
	BLACKHOLERENDER_API double PhotonOrbitRadius(double A);

	/** Parámetro de impacto crítico |L/E| del fotón ecuatorial con L > 0. */
	BLACKHOLERENDER_API double CriticalImpactParameter(double A);

	/** Velocidad angular dphi/dt de la órbita circular ecuatorial de radio R. */
	BLACKHOLERENDER_API double OrbitalFrequency(double R, double A);

	/** Componente u^t de la órbita circular ecuatorial de radio R. */
	BLACKHOLERENDER_API double OrbitalTimeComponent(double R, double A);

	/** Energía específica de la órbita circular ecuatorial de radio R. */
	BLACKHOLERENDER_API double OrbitalEnergy(double R, double A);

	/** Fracción de masa en reposo radiada hasta la ISCO. */
	BLACKHOLERENDER_API double RadiativeEfficiency(double A);

	/**
	 * Flujo por cara del disco de Page y Thorne (1974), en unidades de
	 * Mdot c^6 / (G M)^2. Vale 0 en la ISCO y por dentro de ella.
	 */
	BLACKHOLERENDER_API double PageThorneFlux(double R, double A);

	/**
	 * Intensidad emitida con coseno Mu respecto a la normal, relativa a la isótropa del mismo
	 * flujo: ley de Chandrasekhar para una atmósfera dominada por dispersión, 1 + 2,06 mu.
	 */
	BLACKHOLERENDER_API double LimbDarkening(double Mu);

	/** Radio gravitatorio G M / c^2 en metros. */
	BLACKHOLERENDER_API double GravitationalRadiusMeters(double MassSolar);

	/** Tiempo gravitatorio G M / c^3 en segundos. */
	BLACKHOLERENDER_API double GravitationalTimeSeconds(double MassSolar);

	/** Temperatura efectiva del disco en kelvin. EddingtonRatio es L / L_Edd. */
	BLACKHOLERENDER_API double DiskTemperature(double R, double A, double MassSolar, double EddingtonRatio);

	/**
	 * Máximo de g T en kelvin para un observador lejano sobre el polo (g = 1 / u^t).
	 * Sirve de referencia de exposición, porque incluye el desplazamiento gravitatorio.
	 */
	BLACKHOLERENDER_API double PeakPolarTemperature(double A, double MassSolar, double EddingtonRatio);

	/** Temperatura máxima del disco en kelvin. */
	BLACKHOLERENDER_API double PeakDiskTemperature(double A, double MassSolar, double EddingtonRatio);
}
