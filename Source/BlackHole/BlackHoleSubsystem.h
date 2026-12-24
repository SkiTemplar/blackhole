#pragma once

#include "BlackHoleFilm.h"
#include "BlackHoleParams.h"
#include "CoreMinimal.h"
#include "DiagramPass.h"
#include "Subsystems/WorldSubsystem.h"
#include "BlackHoleSubsystem.generated.h"

class FBlackHoleViewExtension;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnBlackHoleClockAdvanced, double);

/** Estado de la simulación: parámetros, reloj y enlace con la extensión de render. */
UCLASS()
class BLACKHOLE_API UBlackHoleSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	const FBlackHoleParams& GetParams() const { return Params; }
	void SetParams(const FBlackHoleParams& InParams);
	/** Lo que hay que pintar en este momento, también durante una toma. */
	FBlackHoleParams GetVisibleParams() const { return FilmState ? Params.ForFilm() : Params.Effective(); }

	/** Sustituye el trazado por la vista de geodésicas; nullptr vuelve al trazado. */
	void SetDiagram(FBlackHoleDiagramPtr InDiagram) { Diagram = MoveTemp(InDiagram); }

	/** Fase de la órbita de la cámara, que junto a su posición fija su velocidad. */
	void SetCameraPhase(const CameraMotion::FPhase& InPhase) { CameraPhase = InPhase; }

	/** Avisa de cada avance del reloj, en G M / c^3; durante una toma, una vez por fotograma. */
	FOnBlackHoleClockAdvanced OnClockAdvanced;

	/** Tiempo de simulación en unidades de G M / c^3. */
	double GetSimulationTime() const { return SimulationTime; }
	int32 GetAccumulatedSamples() const;

	/** Guarda una captura tras NumFrames fotogramas y, si se pide, cierra la aplicación. */
	void RequestCapture(const FString& Path, int32 NumFrames, bool bShowUI, bool bQuitAfterwards);

	/** Graba una toma; ApplyFrame recibe el avance (de 0 a 1) y coloca la cámara y los parámetros. OnFinished se llama al acabar. */
	void StartFilm(const FBlackHoleFilm& InFilm, TFunction<void(double)> ApplyFrame, TFunction<void()> OnFinished);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void TickCapture();
	void TickFilm();

	struct FCapture
	{
		FString Path;
		int32 FramesLeft = 0;
		bool bShowUI = false;
		bool bQuitAfterwards = false;
	};

	struct FFilmState
	{
		FBlackHoleFilm Film;
		TFunction<void(double)> ApplyFrame;
		TFunction<void()> OnFinished;
		int32 Frame = 0;
		int32 Sample = 0; // Negativo mientras carga el cielo.
	};

	FBlackHoleParams Params;
	CameraMotion::FPhase CameraPhase;
	double SimulationTime = 0.0;
	FBlackHoleDiagramPtr Diagram;
	TSharedPtr<FBlackHoleViewExtension, ESPMode::ThreadSafe> ViewExtension;
	TOptional<FCapture> Capture;
	TOptional<FFilmState> FilmState;
};
