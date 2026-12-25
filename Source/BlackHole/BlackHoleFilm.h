#pragma once

#include "CoreMinimal.h"

/** Valor de `bh.Set` que cambia a lo largo de una toma. */
struct FBlackHoleFilmTrack
{
	FString Name;
	double From = 0.0;
	double To = 0.0;

	/** Lee «nombre=desde:hasta», o «nombre=valor» si no cambia. */
	BLACKHOLE_API static TOptional<FBlackHoleFilmTrack> Parse(const FString& Text);

	/** Lo que no cambia solo se fija al empezar: repetirlo congelaría la cámara en órbita o en caída. */
	bool AppliesAt(double Alpha) const { return Alpha == 0.0 || From != To; }

	/** Valor en Alpha (de 0 a 1). La distancia avanza en proporción, para que el acercamiento parezca uniforme. */
	BLACKHOLE_API double Evaluate(double Alpha) const;
};

/** Toma determinista: cada fotograma acumula varias muestras con el tiempo de la simulación detenido. */
struct FBlackHoleFilm
{
	FString Folder;
	TArray<FBlackHoleFilmTrack> Tracks;
	int32 NumFrames = 1;
	int32 SamplesPerFrame = 8;
	double FramesPerSecond = 30.0;
	bool bQuitAfterwards = false;

	BLACKHOLE_API double AlphaAt(int32 Frame) const;
	/** Avance del reloj de un fotograma al siguiente con ese ritmo; el reloj los suma, porque el ritmo puede cambiar. */
	double ClockStep(double TimeRate) const { return TimeRate / FramesPerSecond; }
	BLACKHOLE_API FString PathAt(int32 Frame) const;
};
