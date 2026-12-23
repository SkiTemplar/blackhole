#include "BeamPass.h"

#include "GlobalShader.h"
#include "RenderGraphUtils.h"
#include "ShaderParameterStruct.h"

namespace
{
	constexpr float WidthToSigma = 1.0f / 2.3548f;
	constexpr float TargetSigma = 5.0f; // Píxeles de la imagen reducida: bastan para no notar la reducción.
	constexpr int32 MaxFactor = 16;
	constexpr float MaxSigma = 40.0f;

	BEGIN_SHADER_PARAMETER_STRUCT(FBeamParameters, )
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float4>, TraceTexture)
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float>, InputTexture)
		SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float>, OutputTexture)
		SHADER_PARAMETER(FIntPoint, InputSize)
		SHADER_PARAMETER(FIntPoint, OutputSize)
		SHADER_PARAMETER(FIntPoint, Direction)
		SHADER_PARAMETER(int32, Factor)
		SHADER_PARAMETER(float, Sigma)
	END_SHADER_PARAMETER_STRUCT()

	class FBeamShader : public FGlobalShader
	{
	public:
		using FParameters = FBeamParameters;
		FBeamShader() = default;
		FBeamShader(const ShaderMetaType::CompiledShaderInitializerType& Initializer) : FGlobalShader(Initializer) {}

		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
		{
			return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
		}
	};

	class FBeamDownsampleCS : public FBeamShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FBeamDownsampleCS);
		SHADER_USE_PARAMETER_STRUCT(FBeamDownsampleCS, FBeamShader);
	};

	class FBeamBlurCS : public FBeamShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FBeamBlurCS);
		SHADER_USE_PARAMETER_STRUCT(FBeamBlurCS, FBeamShader);
	};

	class FBeamPeakCS : public FBeamShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FBeamPeakCS);
		SHADER_USE_PARAMETER_STRUCT(FBeamPeakCS, FBeamShader);
	};

	IMPLEMENT_GLOBAL_SHADER(FBeamDownsampleCS, "/BlackHole/BlackHoleBeam.usf", "DownsampleCS", SF_Compute);
	IMPLEMENT_GLOBAL_SHADER(FBeamBlurCS, "/BlackHole/BlackHoleBeam.usf", "BlurCS", SF_Compute);
	IMPLEMENT_GLOBAL_SHADER(FBeamPeakCS, "/BlackHole/BlackHoleBeam.usf", "PeakCS", SF_Compute);
}

FBlackHoleBeam AddBlackHoleBeamPasses(FRDGBuilder& GraphBuilder, const FGlobalShaderMap* ShaderMap, FRDGTextureRef Trace, float WidthInPixels)
{
	const float FullSigma = FMath::Max(WidthInPixels * WidthToSigma, 0.5f);
	const int32 Factor = FMath::Clamp(FMath::FloorToInt32(FullSigma / TargetSigma), 1, MaxFactor);
	const FIntPoint FullSize = Trace->Desc.Extent;
	const FIntPoint Size = FIntPoint::DivideAndRoundUp(FullSize, Factor);
	const auto MakeTarget = [&GraphBuilder](FIntPoint Extent, const TCHAR* Name)
	{
		return GraphBuilder.CreateTexture(
			FRDGTextureDesc::Create2D(Extent, PF_R32_FLOAT, FClearValueBinding::None, TexCreate_ShaderResource | TexCreate_UAV), Name);
	};

	const FRDGTextureRef Small = MakeTarget(Size, TEXT("BlackHole.BeamSmall"));
	{
		FBeamParameters* Parameters = GraphBuilder.AllocParameters<FBeamParameters>();
		Parameters->TraceTexture = Trace;
		Parameters->OutputTexture = GraphBuilder.CreateUAV(Small);
		Parameters->InputSize = FullSize;
		Parameters->OutputSize = Size;
		Parameters->Factor = Factor;
		FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("BeamDownsample"),
			TShaderMapRef<FBeamDownsampleCS>(ShaderMap), Parameters, FComputeShaderUtils::GetGroupCount(Size, 8));
	}

	const auto AddBlur = [&](FRDGTextureRef Input, FIntPoint Direction)
	{
		const FRDGTextureRef Output = MakeTarget(Size, TEXT("BlackHole.BeamBlur"));
		FBeamParameters* Parameters = GraphBuilder.AllocParameters<FBeamParameters>();
		Parameters->InputTexture = Input;
		Parameters->OutputTexture = GraphBuilder.CreateUAV(Output);
		Parameters->OutputSize = Size;
		Parameters->Direction = Direction;
		Parameters->Sigma = FMath::Min(FullSigma / Factor, MaxSigma);
		FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("BeamBlur"),
			TShaderMapRef<FBeamBlurCS>(ShaderMap), Parameters, FComputeShaderUtils::GetGroupCount(Size, 8));
		return Output;
	};
	const FRDGTextureRef Image = AddBlur(AddBlur(Small, FIntPoint(1, 0)), FIntPoint(0, 1));

	const FRDGTextureRef Peak = MakeTarget(FIntPoint(1, 1), TEXT("BlackHole.BeamPeak"));
	{
		FBeamParameters* Parameters = GraphBuilder.AllocParameters<FBeamParameters>();
		Parameters->InputTexture = Image;
		Parameters->OutputTexture = GraphBuilder.CreateUAV(Peak);
		Parameters->InputSize = Size;
		FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("BeamPeak"),
			TShaderMapRef<FBeamPeakCS>(ShaderMap), Parameters, FIntVector(1, 1, 1));
	}
	return { Image, Peak, FVector2f(1.0f / float(Size.X * Factor), 1.0f / float(Size.Y * Factor)) };
}
