#pragma once

#include "BlackHoleParams.h"
#include "CoreMinimal.h"
#include "DiagramPass.h"
#include "RendererInterface.h"
#include "SceneViewExtension.h"
#include "SkyCatalog.h"

#include <atomic>

/** Datos por fotograma que el hilo de juego entrega al de render. */
struct FBlackHoleFrame
{
	FBlackHoleParams Params;
	FVector4f TetradTime;
	FVector4f TetradForward;
	FVector4f TetradRight;
	FVector4f TetradUp;
	FVector2f TanHalfFov;
	FVector3f CameraPosition;
	float EscapeRadius = 0.0f;
	float StartStep = 0.0f;
	float ForbiddenRadius = 0.0f;
	int32 MaxSteps = 0;
	float SimulationTime = 0.0f;
	float JetScale = 0.0f;
	float ReferenceLogLuminance = 0.0f;
	TSharedPtr<const TArray<float>, ESPMode::ThreadSafe> DiskTemperatures;
	TSharedPtr<const FSkyData, ESPMode::ThreadSafe> SkyData; // Solo hasta que se sube a la GPU.
	FBlackHoleDiagramPtr Diagram; // Si existe, se pinta en lugar del trazado.
	TOptional<uint32> GrainSeed;
	bool bValid = false;
	bool bResetHistory = true;
};

/**
 * Sustituye el color HDR de la escena por el trazado de geodésicas de Kerr, después
 * del motion blur y antes del bloom y del tonemapper. El agujero está en el origen del
 * mundo, con el eje de giro en +Z; la escala está en BlackHoleCoordinates.h. Pensada para una
 * única vista: el historial de acumulación no se separa por vista.
 */
class BLACKHOLERENDER_API FBlackHoleViewExtension final : public FWorldSceneViewExtension
{
public:
	FBlackHoleViewExtension(const FAutoRegister& AutoRegister, UWorld* InWorld);

	/** Descarta las muestras acumuladas: la imagen siguiente empieza de cero. */
	void ResetAccumulation() { bHasLastFrame = false; }

	/** Llamar desde el hilo de juego. Si InDiagram no es nulo, se pinta esa vista en lugar del trazado. */
	void SetState(const FBlackHoleParams& InParams, double InSimulationTime, FBlackHoleDiagramPtr InDiagram);

	/** Fase de la órbita de la cámara; el tipo de movimiento va en los parámetros y la posición, en la vista. */
	void SetCameraPhase(const CameraMotion::FPhase& InPhase) { CameraPhase = InPhase; }

	/** Semilla fija para el grano; sin valor, cambia en cada fotograma. */
	void SetGrainSeed(TOptional<uint32> InSeed) { GrainSeed = InSeed; }

	/** Muestras por píxel acumuladas en el último fotograma. */
	int32 GetAccumulatedSamples() const { return AccumulatedSamples.load(std::memory_order_relaxed); }

	virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override;
	virtual void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& InView,
		FPostProcessingPassDelegateArray& InOutPassCallbacks, bool bIsPassEnabled) override;

private:
	void UploadSky(FRDGBuilder& GraphBuilder);
	FScreenPassTexture Render_RenderThread(FRDGBuilder& GraphBuilder, const FSceneView& View,
		const FPostProcessMaterialInputs& Inputs);

	// Hilo de juego.
	FBlackHoleParams Params;
	double SimulationTime = 0.0;
	TOptional<uint32> GrainSeed;
	CameraMotion::FPhase CameraPhase;
	CameraMotion::FPhase LastCameraPhase;
	FMatrix LastViewProjection = FMatrix::Identity;
	FBlackHoleParams LastParams;
	TSharedPtr<const TArray<float>, ESPMode::ThreadSafe> DiskTemperatures;
	bool bHasLastFrame = false;
	bool bSkyRequested = false;
	TSharedPtr<const FSkyData, ESPMode::ThreadSafe> SkyData;
	FBlackHoleDiagramPtr Diagram;

	// Hilo de render.
	FBlackHoleFrame Frame;
	TRefCountPtr<IPooledRenderTarget> History;
	uint32 HistorySamples = 0;
	FTextureRHIRef SkyMap;
	FTextureRHIRef GasNoise;
	TRefCountPtr<FRDGPooledBuffer> SkyStarOffsets;
	TRefCountPtr<FRDGPooledBuffer> SkyStars;

	std::atomic<int32> AccumulatedSamples{ 0 };
};
