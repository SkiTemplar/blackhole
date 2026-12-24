#include "BlackHolePresets.h"

namespace
{
	/**
	 * Densidad, temperatura y campo elegidos para dar el flujo y el anillo que midió el EHT (ver GasModelTests).
	 * Haz de 20 microsegundos de arco (EHT), en M a la distancia de cada objeto.
	 */
	void SetThickGas(FBlackHolePreset& P, double Density, double Temperature, double Beta, double BeamWidth)
	{
		P.Params.bThickGas = true;
		P.Params.GasDensity = Density;
		P.Params.GasTemperature = Temperature;
		P.Params.GasBeta = Beta;
		P.Params.BeamWidth = BeamWidth;
		P.Params.DiskOuterRadius = 40.0;
		P.Distance = 50.0;
	}

	FBlackHolePreset MakeInitial()
	{
		FBlackHolePreset P;
		P.Id = TEXT("inicial");
		P.Name = TEXT("Inicial");
		P.Note = TEXT("Los valores con los que arranca el visualizador.");
		return P;
	}

	/** Masa e inclinación: EHT (2019). Espín supuesto: los datos no lo fijan. */
	FBlackHolePreset MakeM87()
	{
		FBlackHolePreset P;
		P.Id = TEXT("m87");
		P.Name = TEXT("M87*");
		P.Note = TEXT("Masa e inclinación medidas; espín y reparto del gas supuestos. Se ve en ondas de radio, con color falso.");
		P.Params.Spin = 0.9;
		P.Params.MassSolar = 6.5e9;
		P.Params.EddingtonRatio = 4.0e-6;
		P.Inclination = 17.0;
		SetThickGas(P, 5.0e3, 7.0e11, 0.1, 5.2);
		return P;
	}

	/** Masa: GRAVITY (2022). Espín e inclinación: del orden de los modelos preferidos por el EHT (2022). */
	FBlackHolePreset MakeSgrA()
	{
		FBlackHolePreset P;
		P.Id = TEXT("sgra");
		P.Name = TEXT("Sgr A*");
		P.Note = TEXT("Masa medida; espín e inclinación de los modelos del EHT y reparto del gas supuesto. En ondas de radio, con color falso.");
		P.Params.Spin = 0.94;
		P.Params.MassSolar = 4.3e6;
		P.Params.EddingtonRatio = 1.0e-8;
		P.Inclination = 30.0;
		SetThickGas(P, 1.37e7, 1.7e11, 10.0, 3.9);
		return P;
	}

	FBlackHolePreset MakeQuiet()
	{
		FBlackHolePreset P;
		P.Id = TEXT("tranquilo");
		P.Name = TEXT("Tranquilo");
		P.Note = TEXT("Apenas traga gas: solo se ve la sombra y el cielo deformado.");
		P.Params.EddingtonRatio = FBlackHoleParams::MinEddingtonRatio;
		P.Distance = 45.0;
		P.bCinematic = true; // El disco fino del modo científico sería una lámina negra opaca.
		return P;
	}

	FBlackHolePreset MakeSchwarzschild()
	{
		FBlackHolePreset P;
		P.Id = TEXT("schwarzschild");
		P.Name = TEXT("Schwarzschild");
		P.Note = TEXT("Sin espín: sombra circular y disco desde 6 M. Diez masas solares, como una binaria de rayos X.");
		P.Params.Spin = 0.0;
		P.Params.MassSolar = 10.0;
		P.Params.EddingtonRatio = 0.1;
		P.Params.DiskOuterRadius = 22.0;
		P.Distance = 65.0;
		P.Inclination = 80.0;
		return P;
	}

	FBlackHolePreset MakeQuasar()
	{
		FBlackHolePreset P;
		P.Id = TEXT("cuasar");
		P.Name = TEXT("Cuásar");
		P.Note = TEXT("Traga mucho gas y lanza dos chorros por los polos. Su Doppler se calcula; su forma y su brillo son ilustrativos.");
		P.Params.Spin = 0.95;
		P.Params.MassSolar = 1.0e9;
		P.Params.EddingtonRatio = 0.3;
		P.Params.JetStrength = 0.7;
		P.Distance = 120.0;
		P.Inclination = 70.0;
		P.bCinematic = true;
		return P;
	}

	FBlackHolePreset MakeCinema()
	{
		FBlackHolePreset P;
		P.Id = TEXT("cine");
		P.Name = TEXT("Estilo cine");
		P.Note = TEXT("Sin Doppler ni desplazamiento gravitatorio, como en el cine: simétrico y cálido, pero no es lo que se vería.");
		P.Params.Spin = 0.6;
		P.Params.MassSolar = 1.0e8;
		P.Params.EddingtonRatio = 1.0e-6;
		P.Params.bFrequencyShift = false;
		P.Params.Turbulence = 0.6;
		P.Params.DiskDetail = 1.0;
		P.Params.BloomStrength = 1.8;
		P.Params.Grading = 1.0;
		P.Params.Grain = 0.25;
		P.Distance = 52.0;
		P.Inclination = 84.5;
		P.bCinematic = true;
		return P;
	}
}

namespace BlackHolePresets
{
	const TArray<FBlackHolePreset>& All()
	{
		static const TArray<FBlackHolePreset> Presets = {
			MakeInitial(), MakeM87(), MakeSgrA(), MakeQuiet(), MakeSchwarzschild(), MakeQuasar(), MakeCinema() };
		return Presets;
	}

	const FBlackHolePreset* Find(const FString& Id)
	{
		return All().FindByPredicate([&Id](const FBlackHolePreset& P) { return P.Id == Id.ToLower(); });
	}

	FBlackHoleParams Apply(const FBlackHoleParams& Current, const FBlackHolePreset& Preset)
	{
		FBlackHoleParams Result = Preset.Params;
		Result.StepScale = Current.StepScale;
		Result.MaxSteps = Current.MaxSteps;
		Result.CameraMotion = Current.CameraMotion;
	Result.bCameraTravels = Current.bCameraTravels;
	Result.bRealSky = Current.bRealSky;
		Result.SkyYaw = Current.SkyYaw;
		// Con el brillo real puesto, cambiar de preajuste sirve para comparar.
		Result.bRealBrightness = Current.bRealBrightness;
		Result.FilterDecades = Current.FilterDecades;
		Result.bScientific = Current.bScientific && !Preset.bCinematic;
		return Result.Sanitized();
	}
}
