#pragma once

#include "BlackHoleParams.h"
#include "CoreMinimal.h"
#include "RendererInterface.h"
#include "SceneViewExtension.h"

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
	float SimulationTime = 0.0f;
	float ReferenceLogLuminance = 0.0f;
	TSharedPtr<const TArray<float>, ESPMode::ThreadSafe> DiskTemperatures;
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
	static constexpr double MinCameraRadius = 2.2; // La ergosfera llega a r = 2.

	FBlackHoleViewExtension(const FAutoRegister& AutoRegister, UWorld* InWorld);

	/** Llamar desde el hilo de juego. Con bInEnabled a false se ve la escena de Unreal. */
	void SetState(const FBlackHoleParams& InParams, double InSimulationTime, bool bInEnabled);

	/** Muestras por píxel acumuladas en el último fotograma. */
	int32 GetAccumulatedSamples() const { return AccumulatedSamples.load(std::memory_order_relaxed); }

	virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override;
	virtual void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& InView,
		FPostProcessingPassDelegateArray& InOutPassCallbacks, bool bIsPassEnabled) override;

private:
	FScreenPassTexture Render_RenderThread(FRDGBuilder& GraphBuilder, const FSceneView& View,
		const FPostProcessMaterialInputs& Inputs);

	// Hilo de juego.
	FBlackHoleParams Params;
	double SimulationTime = 0.0;
	FMatrix LastViewProjection = FMatrix::Identity;
	FBlackHoleParams LastParams;
	TSharedPtr<const TArray<float>, ESPMode::ThreadSafe> DiskTemperatures;
	bool bHasLastFrame = false;
	bool bEnabled = true;

	// Hilo de render.
	FBlackHoleFrame Frame;
	TRefCountPtr<IPooledRenderTarget> History;
	uint32 HistorySamples = 0;

	std::atomic<int32> AccumulatedSamples{ 0 };
};
