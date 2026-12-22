#include "DiagramPass.h"

#include "CommonRenderResources.h"
#include "GlobalShader.h"
#include "PipelineStateCache.h"
#include "RenderGraphUtils.h"
#include "SceneView.h"
#include "ShaderParameterStruct.h"

namespace
{
	BEGIN_SHADER_PARAMETER_STRUCT(FBlackHoleLinesParameters, )
		SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FBlackHoleLine>, LineBuffer)
		SHADER_PARAMETER(FMatrix44f, WorldToClip)
		SHADER_PARAMETER(FVector3f, CameraWorldPosition)
		SHADER_PARAMETER(FVector3f, HorizonAxes)
		SHADER_PARAMETER(FVector2f, ViewportMin)
		SHADER_PARAMETER(FVector2f, ViewportSize)
		SHADER_PARAMETER(float, PixelsPerUnitAtDepthOne)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()

	class FBlackHoleLinesVS : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FBlackHoleLinesVS);
		using FParameters = FBlackHoleLinesParameters;
		SHADER_USE_PARAMETER_STRUCT(FBlackHoleLinesVS, FGlobalShader);

		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
		{
			return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
		}
	};

	class FBlackHoleLinesPS : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FBlackHoleLinesPS);
		using FParameters = FBlackHoleLinesParameters;
		SHADER_USE_PARAMETER_STRUCT(FBlackHoleLinesPS, FGlobalShader);

		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
		{
			return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
		}
	};

	IMPLEMENT_GLOBAL_SHADER(FBlackHoleLinesVS, "/BlackHole/BlackHoleLines.usf", "MainVS", SF_Vertex);
	IMPLEMENT_GLOBAL_SHADER(FBlackHoleLinesPS, "/BlackHole/BlackHoleLines.usf", "MainPS", SF_Pixel);
}

void AddBlackHoleDiagramPass(FRDGBuilder& GraphBuilder, const FSceneView& View,
	const FBlackHoleDiagram& Diagram, const FScreenPassRenderTarget& Output)
{
	AddClearRenderTargetPass(GraphBuilder, Output.Texture, FLinearColor::Black, Output.ViewRect);
	if (Diagram.Lines.IsEmpty())
	{
		return;
	}

	const FIntRect Rect = Output.ViewRect;
	FBlackHoleLinesParameters* Parameters = GraphBuilder.AllocParameters<FBlackHoleLinesParameters>();
	Parameters->View = View.ViewUniformBuffer;
	Parameters->LineBuffer = GraphBuilder.CreateSRV(
		CreateStructuredBuffer(GraphBuilder, TEXT("BlackHole.Lines"), Diagram.Lines));
	Parameters->WorldToClip = FMatrix44f(View.ViewMatrices.GetViewProjectionMatrix());
	Parameters->CameraWorldPosition = FVector3f(View.ViewMatrices.GetViewOrigin());
	Parameters->HorizonAxes = Diagram.HorizonAxes;
	Parameters->ViewportMin = FVector2f(Rect.Min);
	Parameters->ViewportSize = FVector2f(Rect.Size());
	Parameters->PixelsPerUnitAtDepthOne = float(0.5 * Rect.Width() * View.ViewMatrices.GetProjectionMatrix().M[0][0]);
	Parameters->RenderTargets[0] = FRenderTargetBinding(Output.Texture, ERenderTargetLoadAction::ELoad);

	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());
	const TShaderMapRef<FBlackHoleLinesVS> VertexShader(ShaderMap);
	const TShaderMapRef<FBlackHoleLinesPS> PixelShader(ShaderMap);
	const uint32 NumLines = Diagram.Lines.Num();

	GraphBuilder.AddPass(RDG_EVENT_NAME("GeodesicLines (%u)", NumLines), Parameters, ERDGPassFlags::Raster,
		[Parameters, VertexShader, PixelShader, Rect, NumLines](FRHICommandList& RHICmdList)
		{
			RHICmdList.SetViewport(Rect.Min.X, Rect.Min.Y, 0.0f, Rect.Max.X, Rect.Max.Y, 1.0f);

			FGraphicsPipelineStateInitializer Pipeline;
			RHICmdList.ApplyCachedRenderTargets(Pipeline);
			// Con el máximo, ni las juntas entre segmentos ni el orden de dibujo dejan marca.
			Pipeline.BlendState = TStaticBlendState<CW_RGBA, BO_Max, BF_One, BF_One, BO_Max, BF_One, BF_One>::GetRHI();
			Pipeline.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
			Pipeline.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
			Pipeline.PrimitiveType = PT_TriangleList;
			Pipeline.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI;
			Pipeline.BoundShaderState.VertexShaderRHI = VertexShader.GetVertexShader();
			Pipeline.BoundShaderState.PixelShaderRHI = PixelShader.GetPixelShader();
			SetGraphicsPipelineState(RHICmdList, Pipeline, 0);

			SetShaderParameters(RHICmdList, VertexShader, VertexShader.GetVertexShader(), *Parameters);
			SetShaderParameters(RHICmdList, PixelShader, PixelShader.GetPixelShader(), *Parameters);
			RHICmdList.DrawPrimitive(0, 2, NumLines);
		});
}
