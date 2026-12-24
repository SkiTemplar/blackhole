#include "BlackHoleViewExtension.h"

#include "BeamPass.h"
#include "BlackHoleCoordinates.h"
#include "Blackbody.h"
#include "GasModel.h"
#include "GlobalShader.h"
#include "KerrGeodesic.h"
#include "KerrPhysics.h"
#include "Math/Halton.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "RenderGraphUtils.h"
#include "PixelShaderUtils.h"
#include "ScreenPass.h"
#include "ShaderParameterStruct.h"
#include "SystemTextures.h"

DECLARE_GPU_STAT_NAMED(BlackHoleTrace, TEXT("BlackHole Trace"));

namespace
{
	constexpr int32 DiskTableSize = 512;
	constexpr double BaseExposure = 0.3; // Deja margen para el lado que se acerca, más brillante.
	constexpr double SunFilterDecades = 10.0; // Filtro con el que la superficie del Sol se pinta como 1.
	constexpr double RadiusTolerance = 1e-6; // Del paso por las unidades de Unreal.
	constexpr double TurbulenceCycle = 4480.0; // 64 periodos de 70 M: ver DiskTurbulence en el shader.
	constexpr uint32 MaxStillSamples = 1024;
	constexpr uint32 MaxAnimatedSamples = 5; // Media móvil corta para no emborronar el giro.

	class FBlackHoleTraceCS : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FBlackHoleTraceCS);
		SHADER_USE_PARAMETER_STRUCT(FBlackHoleTraceCS, FGlobalShader);

		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER(FVector4f, TetradTime)
			SHADER_PARAMETER(FVector4f, TetradForward)
			SHADER_PARAMETER(FVector4f, TetradRight)
			SHADER_PARAMETER(FVector4f, TetradUp)
			SHADER_PARAMETER(FVector3f, CameraPosition)
			SHADER_PARAMETER(float, Spin)
			SHADER_PARAMETER(FVector2f, Jitter)
			SHADER_PARAMETER(FVector2f, TanHalfFov)
			SHADER_PARAMETER(FIntPoint, OutputSize)
			SHADER_PARAMETER(float, HorizonRadius)
			SHADER_PARAMETER(float, EscapeRadius)
			SHADER_PARAMETER(float, StepScale)
			SHADER_PARAMETER(float, StartStep)
			SHADER_PARAMETER(float, ForbiddenRadius)
			SHADER_PARAMETER(int32, MaxSteps)
			SHADER_PARAMETER(float, DiskInnerRadius)
			SHADER_PARAMETER(float, DiskOuterRadius)
			SHADER_PARAMETER(float, SimulationTime)
			SHADER_PARAMETER(float, Turbulence)
			SHADER_PARAMETER(float, DiskDetail)
			SHADER_PARAMETER(float, PixelAngle)
			SHADER_PARAMETER(float, ReferenceLogLuminance)
			SHADER_PARAMETER(float, ExposureScale)
			SHADER_PARAMETER(float, SkyScale)
			SHADER_PARAMETER(float, JetScale)
			SHADER_PARAMETER(float, DiskOpacity)
			SHADER_PARAMETER(float, HistoryWeight)
			SHADER_PARAMETER(uint32, bShowDisk)
			SHADER_PARAMETER(uint32, bFrequencyShift)
			SHADER_PARAMETER(uint32, bLimbDarkening)
			SHADER_PARAMETER(uint32, bShowSky)
			SHADER_PARAMETER(uint32, bSilhouette)
			SHADER_PARAMETER(uint32, bThickGas)
			SHADER_PARAMETER(float, GasInnerTemperature)
			SHADER_PARAMETER(float, GasOpacityScale)
			SHADER_PARAMETER(float, GasFieldScale)
			SHADER_PARAMETER(float, GasThickness)
			SHADER_PARAMETER(float, GasOuterRadius)
			SHADER_PARAMETER(float, GasReference)
			SHADER_PARAMETER_TEXTURE(Texture3D<float>, GasNoise)
			SHADER_PARAMETER_SAMPLER(SamplerState, GasNoiseSampler)
			SHADER_PARAMETER(uint32, bRealSky)
			SHADER_PARAMETER(FVector3f, GalaxyCenter)
			SHADER_PARAMETER(FVector3f, GalaxyRotation)
			SHADER_PARAMETER(FVector3f, GalaxyPole)
			SHADER_PARAMETER_TEXTURE(Texture2D<float4>, SkyMap)
			SHADER_PARAMETER_SAMPLER(SamplerState, SkyMapSampler)
			SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<uint>, SkyStarOffsets)
			SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FSkyStar>, SkyStars)
			SHADER_PARAMETER(int32, DiskTableSize)
			SHADER_PARAMETER(int32, BlackbodyTableSize)
			SHADER_PARAMETER(float, BlackbodyMinTemperature)
			SHADER_PARAMETER(float, BlackbodyMaxTemperature)
			SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float>, DiskTemperatureTable)
			SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, BlackbodyTable)
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float4>, HistoryTexture)
			SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float4>, OutputTexture)
		END_SHADER_PARAMETER_STRUCT()

		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
		{
			return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
		}
	};

	class FBlackHoleCompositePS : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FBlackHoleCompositePS);
		SHADER_USE_PARAMETER_STRUCT(FBlackHoleCompositePS, FGlobalShader);

		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float4>, TraceTexture)
			SHADER_PARAMETER(FIntPoint, OutputOffset)
			SHADER_PARAMETER(FVector2f, OutputSize)
			SHADER_PARAMETER(float, Grading)
			SHADER_PARAMETER(float, Grain)
			SHADER_PARAMETER(uint32, GrainSeed)
			SHADER_PARAMETER(uint32, bTelescopeView)
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float>, BeamTexture)
			SHADER_PARAMETER_RDG_TEXTURE(Texture2D<float>, BeamPeak)
			SHADER_PARAMETER_SAMPLER(SamplerState, BeamSampler)
			SHADER_PARAMETER(FVector2f, BeamUvScale)
			RENDER_TARGET_BINDING_SLOTS()
		END_SHADER_PARAMETER_STRUCT()

		static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
		{
			return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
		}
	};

	IMPLEMENT_GLOBAL_SHADER(FBlackHoleTraceCS, "/BlackHole/BlackHoleTrace.usf", "MainCS", SF_Compute);
	IMPLEMENT_GLOBAL_SHADER(FBlackHoleCompositePS, "/BlackHole/BlackHoleComposite.usf", "MainPS", SF_Pixel);

	/** Temperatura del disco, uniforme en log(r) desde la ISCO hasta el borde exterior. */
	TSharedPtr<const TArray<float>, ESPMode::ThreadSafe> BuildDiskTable(const FBlackHoleParams& P)
	{
		TSharedRef<TArray<float>, ESPMode::ThreadSafe> Table = MakeShared<TArray<float>, ESPMode::ThreadSafe>();
		Table->Reserve(DiskTableSize);
		const double Inner = Kerr::IscoRadius(P.Spin);
		const double LogRange = FMath::Loge(P.DiskOuterRadius / Inner);
		for (int32 I = 0; I < DiskTableSize; ++I)
		{
			const double R = Inner * FMath::Exp(LogRange * I / (DiskTableSize - 1));
			Table->Add(float(Kerr::DiskTemperature(R, P.Spin, P.MassSolar, P.EddingtonRatio)));
		}
		return Table;
	}

	/** Logaritmo de la luminancia que se pinta como 1. */
	float ReferenceLuminance(const FBlackHoleParams& P)
	{
		if (P.bRealBrightness)
		{
			return float(Blackbody::Evaluate(Blackbody::SunTemperature).W
				+ (P.FilterDecades - SunFilterDecades) * FMath::Loge(10.0));
		}
		return Blackbody::Evaluate(FMath::Max(
			Blackbody::MinVisibleTemperature,
			Kerr::PeakPolarTemperature(P.Spin, P.MassSolar, P.EddingtonRatio))).W;
	}

	/** Rejilla periódica de valores aleatorios para los grumos del gas; el tamaño coincide con GasFbm en el shader. */
	FTextureRHIRef CreateGasNoise(FRHICommandListImmediate& RHICmdList)
	{
		constexpr int32 Size = 32;
		FRandomStream Random(20190410);
		TArray<uint8> Values;
		Values.Reserve(Size * Size * Size);
		for (int32 I = 0; I < Size * Size * Size; ++I)
		{
			Values.Add(uint8(Random.RandRange(0, 255)));
		}
		const FTextureRHIRef Texture = RHICmdList.CreateTexture(
			FRHITextureCreateDesc::Create3D(TEXT("BlackHole.GasNoise"), Size, Size, Size, PF_G8)
			.SetFlags(ETextureCreateFlags::ShaderResource)
			.SetInitialState(ERHIAccess::SRVMask));
		RHICmdList.UpdateTexture3D(Texture, 0, FUpdateTextureRegion3D(0, 0, 0, 0, 0, 0, Size, Size, Size),
			Size, Size * Size, Values.GetData());
		return Texture;
	}

	FVector2f SampleJitter(uint32 Index)
	{
		const uint32 Wrapped = Index % MaxStillSamples;
		return Wrapped == 0
			? FVector2f::ZeroVector
			: FVector2f(Halton(Wrapped, 2) - 0.5f, Halton(Wrapped, 3) - 0.5f);
	}
}

FBlackHoleViewExtension::FBlackHoleViewExtension(const FAutoRegister& AutoRegister, UWorld* InWorld)
	: FWorldSceneViewExtension(AutoRegister, InWorld)
{
}

void FBlackHoleViewExtension::SetState(const FBlackHoleParams& InParams, double InSimulationTime, FBlackHoleDiagramPtr InDiagram)
{
	check(IsInGameThread());
	Diagram = MoveTemp(InDiagram);
	Params = InParams.Sanitized();
	SimulationTime = InSimulationTime;
}

void FBlackHoleViewExtension::SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView)
{
	const FVector3d Position = BlackHoleCoordinates::PositionToPhysical(InView.ViewLocation);
	const FMatrix ViewProjection = InView.ViewMatrices.GetViewProjectionMatrix();
	const FMatrix& Projection = InView.ViewMatrices.GetProjectionMatrix();

	const bool bTraceChanged = Params.TraceKey() != LastParams.TraceKey();
	if (!DiskTemperatures || bTraceChanged)
	{
		DiskTemperatures = BuildDiskTable(Params);
	}

	if (Params.bRealSky && !bSkyRequested)
	{
		bSkyRequested = true;
		SkyData = SkyCatalog::Load();
	}

	FBlackHoleFrame NewFrame;
	NewFrame.SkyData = MoveTemp(SkyData);
	NewFrame.Params = Params;
	NewFrame.DiskTemperatures = DiskTemperatures;
	NewFrame.GrainSeed = GrainSeed;
	NewFrame.Diagram = Diagram;
	NewFrame.bValid = !Diagram && Position.Length() >= CameraMotion::MinRadius(Params.CameraMotion, CameraPhase.Tilt, Params.Spin) - RadiusTolerance;
	NewFrame.bResetHistory = !bHasLastFrame || bTraceChanged || CameraPhase != LastCameraPhase || !ViewProjection.Equals(LastViewProjection, 1e-6);

	if (NewFrame.bValid)
	{
		const FMatrix& View = InView.ViewMatrices.GetViewMatrix();
		const double Time = SimulationTime + (Params.CameraMotion == ECameraMotion::Fall
			? CameraMotion::FallClockOffset(Position.Length(), Params.Spin) : 0.0);
		NewFrame.SimulationTime = float(FMath::Fmod(Time, TurbulenceCycle) + TurbulenceCycle);
		const KerrGeodesic::FTetrad Tetrad = CameraMotion::MakeTetrad(
			Params.CameraMotion, CameraPhase, Position,
			BlackHoleCoordinates::DirectionToPhysical(View.GetColumn(2)),
			BlackHoleCoordinates::DirectionToPhysical(View.GetColumn(0)),
			BlackHoleCoordinates::DirectionToPhysical(View.GetColumn(1)),
			Params.Spin);
		NewFrame.TetradTime = FVector4f(Tetrad.Time);
		NewFrame.TetradForward = FVector4f(Tetrad.Forward);
		NewFrame.TetradRight = FVector4f(Tetrad.Right);
		NewFrame.TetradUp = FVector4f(Tetrad.Up);
		NewFrame.TanHalfFov = FVector2f(float(1.0 / Projection.M[0][0]), float(1.0 / Projection.M[1][1]));
		NewFrame.CameraPosition = FVector3f(Tetrad.Position);
		// La cámara quieta nunca está tan cerca del horizonte como para necesitarlo.
		NewFrame.StartStep = Params.CameraMotion == ECameraMotion::Still
			? UE_BIG_NUMBER : float(KerrGeodesic::StartStepLength(Position.Length(), Params.Spin));
		constexpr double NearRadius = 5.0; // Más lejos, ningún rayo tiene energía casi nula en el infinito.
		NewFrame.ForbiddenRadius = Params.CameraMotion != ECameraMotion::Still && Position.Length() < NearRadius
			? float(Position.Length()) : UE_BIG_NUMBER;
		NewFrame.EscapeRadius = float(FMath::Max(1000.0, 4.0 * Position.Length()));
		NewFrame.ReferenceLogLuminance = ReferenceLuminance(Params);
		// Los chorros acompañan al brillo del disco: si traga menos, también se apagan.
		constexpr float MaxLogRatio = 20.0f;
		const float PeakLogLuminance = Blackbody::Evaluate(
			Kerr::PeakPolarTemperature(Params.Spin, Params.MassSolar, Params.EddingtonRatio)).W;
		NewFrame.JetScale = float(Params.JetStrength)
			* FMath::Exp(FMath::Min(PeakLogLuminance - NewFrame.ReferenceLogLuminance, MaxLogRatio));
	}

	LastParams = Params;
	LastCameraPhase = CameraPhase;
	LastViewProjection = ViewProjection;
	bHasLastFrame = NewFrame.bValid; // Al volver de otra vista se empieza a acumular de cero.

	ENQUEUE_RENDER_COMMAND(BlackHoleSetFrame)(
		[Self = StaticCastSharedRef<FBlackHoleViewExtension>(AsShared()), NewFrame = MoveTemp(NewFrame)](FRHICommandListImmediate&)
		{
			// Si un fotograma no llega a pintarse, su reinicio pendiente no se pierde.
			const bool bPendingReset = Self->Frame.bResetHistory;
			const TSharedPtr<const FSkyData, ESPMode::ThreadSafe> PendingSky = Self->Frame.SkyData;
			Self->Frame = NewFrame;
			if (!Self->Frame.SkyData)
			{
				Self->Frame.SkyData = PendingSky;
			}
			Self->Frame.bResetHistory |= bPendingReset;
		});
}

void FBlackHoleViewExtension::SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& InView,
	FPostProcessingPassDelegateArray& InOutPassCallbacks, bool bIsPassEnabled)
{
	if (Pass == EPostProcessingPass::MotionBlur && InView.GetFeatureLevel() >= ERHIFeatureLevel::SM5)
	{
		InOutPassCallbacks.Add(FPostProcessingPassDelegate::CreateSP(
			StaticCastSharedRef<FBlackHoleViewExtension>(AsShared()), &FBlackHoleViewExtension::Render_RenderThread));
	}
}

void FBlackHoleViewExtension::UploadSky(FRDGBuilder& GraphBuilder)
{
	const TSharedPtr<const FSkyData, ESPMode::ThreadSafe> Data = MoveTemp(Frame.SkyData);
	Frame.SkyData.Reset();
	if (!Data)
	{
		return;
	}
	FRHICommandListImmediate& RHICmdList = GraphBuilder.RHICmdList;
	SkyMap = RHICmdList.CreateTexture(FRHITextureCreateDesc::Create2D(TEXT("BlackHole.SkyMap"), Data->MapSize, PF_B8G8R8A8)
		.SetNumMips(uint8(Data->MapMips.Num()))
		.SetFlags(ETextureCreateFlags::ShaderResource | ETextureCreateFlags::SRGB)
		.SetInitialState(ERHIAccess::SRVMask));
	FIntPoint Size = Data->MapSize;
	for (int32 Mip = 0; Mip < Data->MapMips.Num(); ++Mip)
	{
		RHICmdList.UpdateTexture2D(SkyMap, Mip, FUpdateTextureRegion2D(0, 0, 0, 0, Size.X, Size.Y),
			Size.X * sizeof(FColor), reinterpret_cast<const uint8*>(Data->MapMips[Mip].GetData()));
		Size = FIntPoint(FMath::Max(1, Size.X / 2), FMath::Max(1, Size.Y / 2));
	}
	SkyStarOffsets = GraphBuilder.ConvertToExternalBuffer(
		CreateStructuredBuffer(GraphBuilder, TEXT("BlackHole.SkyStarOffsets"), Data->Grid.Offsets));
	SkyStars = GraphBuilder.ConvertToExternalBuffer(
		CreateStructuredBuffer(GraphBuilder, TEXT("BlackHole.SkyStars"), Data->Grid.Stars));
}

FScreenPassTexture FBlackHoleViewExtension::Render_RenderThread(FRDGBuilder& GraphBuilder, const FSceneView& View,
	const FPostProcessMaterialInputs& Inputs)
{
	if (Frame.Diagram)
	{
		RDG_EVENT_SCOPE(GraphBuilder, "BlackHole Diagram");
		const FScreenPassTexture Input = FScreenPassTexture::CopyFromSlice(
			GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));
		FScreenPassRenderTarget DiagramOutput = Inputs.OverrideOutput;
		if (!DiagramOutput.IsValid())
		{
			DiagramOutput = FScreenPassRenderTarget::CreateFromInput(
				GraphBuilder, Input, ERenderTargetLoadAction::ENoAction, TEXT("BlackHole.Diagram"));
		}
		AddBlackHoleDiagramPass(GraphBuilder, View, *Frame.Diagram, DiagramOutput);
		return FScreenPassTexture(DiagramOutput);
	}
	if (!Frame.bValid)
	{
		return Inputs.ReturnUntouchedSceneColorForPostProcessing(GraphBuilder);
	}

	RDG_EVENT_SCOPE_STAT(GraphBuilder, BlackHoleTrace, "BlackHole");
	RDG_GPU_STAT_SCOPE(GraphBuilder, BlackHoleTrace);

	const FScreenPassTexture SceneColor = FScreenPassTexture::CopyFromSlice(
		GraphBuilder, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));
	const FIntPoint Size = SceneColor.ViewRect.Size();
	const FBlackHoleParams& P = Frame.Params;
	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(View.GetFeatureLevel());

	const bool bDiskAnimated = P.bShowDisk && (P.Turbulence > 0.0 || P.DiskDetail > 0.0);
	const bool bAnimated = !P.bSilhouette && P.TimeRate > 0.0 && (bDiskAnimated || P.JetStrength > 0.0);
	if (Frame.bResetHistory || !History || History->GetDesc().Extent != Size)
	{
		HistorySamples = 0;
	}
	Frame.bResetHistory = false;

	const uint32 PreviousSamples = FMath::Min(HistorySamples, (bAnimated ? MaxAnimatedSamples : MaxStillSamples) - 1);
	const FRDGTextureRef HistoryTexture = PreviousSamples > 0
		? GraphBuilder.RegisterExternalTexture(History)
		: GSystemTextures.GetBlackDummy(GraphBuilder);
	const FRDGTextureRef TraceTexture = GraphBuilder.CreateTexture(
		FRDGTextureDesc::Create2D(Size, PF_A32B32G32R32F, FClearValueBinding::None, TexCreate_ShaderResource | TexCreate_UAV),
		TEXT("BlackHole.Trace"));

	UploadSky(GraphBuilder);
	const bool bRealSky = P.bRealSky && SkyMap.IsValid();
	const SkyCatalog::FAxes Axes = SkyCatalog::MakeAxes(P.SkyYaw);

	FBlackHoleTraceCS::FParameters* Trace = GraphBuilder.AllocParameters<FBlackHoleTraceCS::FParameters>();
	Trace->TetradTime = Frame.TetradTime;
	Trace->TetradForward = Frame.TetradForward;
	Trace->TetradRight = Frame.TetradRight;
	Trace->TetradUp = Frame.TetradUp;
	Trace->CameraPosition = Frame.CameraPosition;
	Trace->Spin = float(P.Spin);
	Trace->Jitter = SampleJitter(HistorySamples);
	Trace->TanHalfFov = Frame.TanHalfFov;
	Trace->OutputSize = Size;
	Trace->HorizonRadius = float(Kerr::HorizonRadius(P.Spin));
	Trace->EscapeRadius = Frame.EscapeRadius;
	Trace->StepScale = float(P.StepScale);
	Trace->StartStep = Frame.StartStep;
	Trace->ForbiddenRadius = Frame.ForbiddenRadius;
	Trace->MaxSteps = P.MaxSteps;
	Trace->DiskInnerRadius = float(Kerr::IscoRadius(P.Spin));
	Trace->DiskOuterRadius = float(P.DiskOuterRadius);
	Trace->SimulationTime = Frame.SimulationTime;
	Trace->Turbulence = float(P.Turbulence);
	Trace->DiskDetail = float(P.DiskDetail);
	Trace->PixelAngle = 2.0f * Frame.TanHalfFov.X / float(Size.X);
	Trace->ReferenceLogLuminance = Frame.ReferenceLogLuminance;
	Trace->ExposureScale = float(BaseExposure);
	// El filtro del brillo real también oscurece las estrellas.
	Trace->SkyScale = P.bRealBrightness ? float(FMath::Pow(10.0, -P.FilterDecades)) : 1.0f;
	Trace->JetScale = Frame.JetScale;
	Trace->DiskOpacity = float(P.DiskOpacity());
	Trace->HistoryWeight = float(PreviousSamples) / float(PreviousSamples + 1);
	Trace->bShowDisk = P.bShowDisk;
	Trace->bFrequencyShift = P.bFrequencyShift;
	Trace->bLimbDarkening = P.bLimbDarkening;
	Trace->bShowSky = P.bShowSky;
	Trace->bSilhouette = P.bSilhouette;
	const GasModel::FGas Gas = GasModel::MakeGas(P);
	const GasModel::FScales GasScales = GasModel::MakeScales(Gas);
	Trace->bThickGas = P.bThickGas;
	Trace->GasInnerTemperature = float(GasScales.Temperature);
	Trace->GasOpacityScale = float(GasScales.Opacity);
	Trace->GasFieldScale = float(GasScales.Field);
	Trace->GasThickness = float(Gas.Thickness);
	Trace->GasOuterRadius = float(Gas.OuterRadius);
	if (!GasNoise.IsValid())
	{
		GasNoise = CreateGasNoise(GraphBuilder.RHICmdList);
	}
	Trace->GasNoise = GasNoise;
	Trace->GasNoiseSampler = TStaticSamplerState<SF_Bilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();
	Trace->GasReference = float(GasModel::ReferenceIntensity(Gas));
	Trace->bRealSky = bRealSky;
	Trace->GalaxyCenter = FVector3f(Axes.Center);
	Trace->GalaxyRotation = FVector3f(Axes.Rotation);
	Trace->GalaxyPole = FVector3f(Axes.Pole);
	Trace->SkyMap = SkyMap.IsValid() ? SkyMap : GBlackTexture->TextureRHI;
	Trace->SkyMapSampler = TStaticSamplerState<SF_Trilinear, AM_Wrap, AM_Clamp>::GetRHI();
	Trace->SkyStarOffsets = GraphBuilder.CreateSRV(SkyStarOffsets.IsValid()
		? GraphBuilder.RegisterExternalBuffer(SkyStarOffsets)
		: GSystemTextures.GetDefaultStructuredBuffer(GraphBuilder, sizeof(uint32)));
	Trace->SkyStars = GraphBuilder.CreateSRV(SkyStars.IsValid()
		? GraphBuilder.RegisterExternalBuffer(SkyStars)
		: GSystemTextures.GetDefaultStructuredBuffer(GraphBuilder, sizeof(FSkyStar)));
	Trace->DiskTableSize = DiskTableSize;
	Trace->BlackbodyTableSize = Blackbody::TableSize;
	Trace->BlackbodyMinTemperature = float(Blackbody::MinTemperature);
	Trace->BlackbodyMaxTemperature = float(Blackbody::MaxTemperature);
	Trace->DiskTemperatureTable = GraphBuilder.CreateSRV(
		CreateStructuredBuffer(GraphBuilder, TEXT("BlackHole.DiskTemperature"), *Frame.DiskTemperatures));
	Trace->BlackbodyTable = GraphBuilder.CreateSRV(
		CreateStructuredBuffer(GraphBuilder, TEXT("BlackHole.Blackbody"), Blackbody::GetTable()));
	Trace->HistoryTexture = HistoryTexture;
	Trace->OutputTexture = GraphBuilder.CreateUAV(TraceTexture);

	FComputeShaderUtils::AddPass(GraphBuilder, RDG_EVENT_NAME("KerrTrace %dx%d", Size.X, Size.Y),
		TShaderMapRef<FBlackHoleTraceCS>(ShaderMap), Trace, FComputeShaderUtils::GetGroupCount(Size, 8));

	++HistorySamples;
	GraphBuilder.QueueTextureExtraction(TraceTexture, &History);
	AccumulatedSamples.store(int32(PreviousSamples + 1), std::memory_order_relaxed);

	FScreenPassRenderTarget Output = Inputs.OverrideOutput;
	if (!Output.IsValid())
	{
		Output = FScreenPassRenderTarget::CreateFromInput(
			GraphBuilder, SceneColor, ERenderTargetLoadAction::ENoAction, TEXT("BlackHole.SceneColor"));
	}

	FBlackHoleCompositePS::FParameters* Composite = GraphBuilder.AllocParameters<FBlackHoleCompositePS::FParameters>();
	Composite->View = View.ViewUniformBuffer;
	Composite->TraceTexture = TraceTexture;
	Composite->OutputOffset = Output.ViewRect.Min;
	Composite->OutputSize = FVector2f(Size);
	Composite->Grading = float(P.Grading);
	Composite->Grain = float(P.Grain);
	Composite->GrainSeed = Frame.GrainSeed.Get(GFrameNumberRenderThread);
	const FBlackHoleBeam Beam = P.bTelescopeView
		? AddBlackHoleBeamPasses(GraphBuilder, ShaderMap, TraceTexture,
			float(P.BeamWidth) / FVector3f(Frame.CameraPosition).Length() / Trace->PixelAngle)
		: FBlackHoleBeam{ GSystemTextures.GetBlackDummy(GraphBuilder), GSystemTextures.GetBlackDummy(GraphBuilder) };
	Composite->bTelescopeView = P.bTelescopeView;
	Composite->BeamTexture = Beam.Image;
	Composite->BeamPeak = Beam.Peak;
	Composite->BeamSampler = TStaticSamplerState<SF_Bilinear, AM_Clamp, AM_Clamp>::GetRHI();
	Composite->BeamUvScale = Beam.UvScale;
	Composite->RenderTargets[0] = Output.GetRenderTargetBinding();
	FPixelShaderUtils::AddFullscreenPass(GraphBuilder, ShaderMap, RDG_EVENT_NAME("Composite"),
		TShaderMapRef<FBlackHoleCompositePS>(ShaderMap), Composite, Output.ViewRect);

	return FScreenPassTexture(Output);
}
