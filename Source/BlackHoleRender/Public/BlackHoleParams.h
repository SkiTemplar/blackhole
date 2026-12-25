#pragma once

#include "CameraMotion.h"
#include "CoreMinimal.h"

/** Parámetros del visualizador. Las longitudes van en unidades de G M / c^2. */
struct FBlackHoleParams
{
	double Spin = 0.9;
	double MassSolar = 6.5e9;       // Del orden de M87*.
	double EddingtonRatio = 1.0e-4; // Cuánto gas traga: luminosidad entre la de Eddington.
	double DiskOuterRadius = 18.0;
	double TimeRate = 4.0;          // Unidades de G M / c^3 por segundo real.
	double Turbulence = 0.35;       // Modulación ilustrativa de la temperatura; 0 = disco analítico.
	double DiskDetail = 0.7;        // Filamentos y borde deshilachado, también ilustrativos.
	double ExposureEV = 0.0;
	double StepScale = 0.08;        // Longitud del paso RK4 en fracciones del radio.
	int32 MaxSteps = 1300;          // Con menos, los rayos casi críticos se agotan y la sombra crece a espín extremo.
	bool bShowDisk = true;
	bool bFrequencyShift = true;    // Doppler y desplazamiento gravitatorio.
	bool bLimbDarkening = true;     // Atmósfera dominada por dispersión de electrones.
	bool bShowSky = true;
	bool bRealSky = true;           // Catálogos reales, vistos desde la Tierra; si no, estrellas inventadas.
	double SkyYaw = 0.0;            // Giro del cielo real, en grados; 0 = centro galáctico tras el agujero.
	bool bRealBrightness = false;   // Exposición fija: el brillo del disco es el absoluto.
	double FilterDecades = 10.0;    // Filtro del brillo real, en potencias de diez; 0 = ojo adaptado a la oscuridad.
	bool bScientific = false;       // Apaga todo lo ilustrativo sin perder los valores elegidos.
	bool bAutoExposure = true;
	double BloomStrength = 1.2;
	double Grading = 0.8;           // Gradación de color y viñeta; 0 = sin tocar.
	double Grain = 0.0;
	double JetStrength = 0.0;       // Chorros polares; su forma y su brillo son ilustrativos.
	bool bThickGas = false;         // Gas caliente y translúcido a 230 GHz en vez del disco fino. Ver GasModel.h.
	double GasDensity = 7.0e6;      // Electrones por cm^3 a r = 2 M.
	double GasThickness = 0.3;      // Anchura en cos(theta).
	double GasTemperature = 1.7e11; // De los electrones, en kelvin, a r = 2 M.
	double GasBeta = 10.0;          // Presión del gas entre la magnética.
	bool bTelescopeView = false;    // Imagen del gas emborronada a la resolución del EHT.
	double BeamWidth = 5.2;         // Anchura a media altura del haz, en M a la distancia del agujero.
	ECameraMotion CameraMotion = ECameraMotion::Still; // Añade la aberración y el Doppler de su velocidad.
	bool bCameraTravels = true;     // La cámara en movimiento recorre su trayectoria; si no, se queda en ese instante.
	bool bSilhouette = false;       // Blanco = el rayo escapa; negro = cae. Para validar la sombra.

	static constexpr double MinEddingtonRatio = 1.0e-10;
	static constexpr double MaxFilterDecades = 13.0;
	static constexpr double MinGasDensity = 1.0e2;
	static constexpr double MaxGasDensity = 1.0e9;
	static constexpr double MinGasTemperature = 3.0e10;
	static constexpr double MaxGasTemperature = 2.0e12;

	bool operator==(const FBlackHoleParams&) const = default;

	/** Copia con cada valor recortado a su intervalo admisible. */
	BLACKHOLERENDER_API FBlackHoleParams Sanitized() const;

	/** Copia que hay que pintar: el modo científico y la silueta anulan lo ilustrativo. */
	BLACKHOLERENDER_API FBlackHoleParams Effective() const;

	/**
	 * Como Effective(), durante una toma: el tiempo se detiene en cada fotograma y la exposición es fija,
	 * porque la automática depende de los fotogramas anteriores y dos tomas iguales saldrían distintas.
	 */
	BLACKHOLERENDER_API FBlackHoleParams ForFilm() const;

	/** Opacidad ilustrativa del disco: se vuelve transparente cuando apenas queda gas. */
	BLACKHOLERENDER_API double DiskOpacity() const;

	/** Cierto si la imagen cambia con el tiempo aunque la cámara no se mueva: entonces no se pueden acumular muchas muestras. */
	BLACKHOLERENDER_API bool IsAnimated() const;

	/** Copia sin lo que se aplica después del trazado: si no cambia, la acumulación sigue siendo válida. */
	BLACKHOLERENDER_API FBlackHoleParams TraceKey() const;
};
