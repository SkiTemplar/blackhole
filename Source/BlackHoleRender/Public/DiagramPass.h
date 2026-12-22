#pragma once

#include "CoreMinimal.h"
#include "RenderGraphFwd.h"
#include "ScreenPass.h"

/** Segmento de la vista de geodésicas; la disposición coincide con la de BlackHoleLines.usf. */
struct FBlackHoleLine
{
	FVector3f Start;
	float HalfWidth = 1.0f; // En unidades de Unreal.
	FVector3f End;
	float Padding = 0.0f;
	FLinearColor Color;
};
static_assert(sizeof(FBlackHoleLine) == 48);

/** Geometría inmutable de la vista, compartida entre el hilo de juego y el de render. */
struct FBlackHoleDiagram
{
	TArray<FBlackHoleLine> Lines;
	FVector3f HorizonAxes = FVector3f::OneVector; // Semiejes del esferoide, en unidades de Unreal.
};

using FBlackHoleDiagramPtr = TSharedPtr<const FBlackHoleDiagram, ESPMode::ThreadSafe>;

/**
 * Pinta la vista sobre fondo negro en Output. Usa una pasada propia porque ULineBatchComponent
 * se compone después del antialiasing y no existe en las compilaciones Shipping.
 */
void AddBlackHoleDiagramPass(FRDGBuilder& GraphBuilder, const FSceneView& View,
	const FBlackHoleDiagram& Diagram, const FScreenPassRenderTarget& Output);
