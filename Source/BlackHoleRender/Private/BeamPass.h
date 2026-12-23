#pragma once

#include "RenderGraphDefinitions.h"

class FGlobalShaderMap;

/** Imagen del gas vista con la resolución de un telescopio. */
struct FBlackHoleBeam
{
	FRDGTextureRef Image = nullptr;
	FRDGTextureRef Peak = nullptr; // Un solo píxel: el máximo de Image.
	FVector2f UvScale = FVector2f::ZeroVector; // De píxeles de la pantalla a coordenadas de Image.
};

/** Convoluciona el canal alfa de Trace con un haz gaussiano de anchura a media altura WidthInPixels. */
FBlackHoleBeam AddBlackHoleBeamPasses(FRDGBuilder& GraphBuilder, const FGlobalShaderMap* ShaderMap, FRDGTextureRef Trace, float WidthInPixels);
