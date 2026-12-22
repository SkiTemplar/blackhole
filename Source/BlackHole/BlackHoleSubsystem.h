#pragma once

#include "BlackHoleParams.h"
#include "CoreMinimal.h"
#include "DiagramPass.h"
#include "Subsystems/WorldSubsystem.h"
#include "BlackHoleSubsystem.generated.h"

class FBlackHoleViewExtension;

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

	/** Sustituye el trazado por la vista de geodésicas; nullptr vuelve al trazado. */
	void SetDiagram(FBlackHoleDiagramPtr InDiagram) { Diagram = MoveTemp(InDiagram); }

	/** Tiempo de simulación en unidades de G M / c^3. */
	double GetSimulationTime() const { return SimulationTime; }
	int32 GetAccumulatedSamples() const;

	/** Guarda una captura tras NumFrames fotogramas y, si se pide, cierra la aplicación. */
	void RequestCapture(const FString& Path, int32 NumFrames, bool bShowUI, bool bQuitAfterwards);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void TickCapture();

	struct FCapture
	{
		FString Path;
		int32 FramesLeft = 0;
		bool bShowUI = false;
		bool bQuitAfterwards = false;
	};

	FBlackHoleParams Params;
	double SimulationTime = 0.0;
	FBlackHoleDiagramPtr Diagram;
	TSharedPtr<FBlackHoleViewExtension, ESPMode::ThreadSafe> ViewExtension;
	TOptional<FCapture> Capture;
};
