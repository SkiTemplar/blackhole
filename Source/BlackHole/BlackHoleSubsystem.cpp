#include "BlackHoleSubsystem.h"

#include "BlackHole.h"
#include "BlackHoleViewExtension.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"

namespace
{
	/** Margen para que la captura termine de escribirse antes de cerrar. */
	constexpr int32 QuitDelayFrames = 30;
}

bool UBlackHoleSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBlackHoleSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	ViewExtension = FSceneViewExtensions::NewExtension<FBlackHoleViewExtension>(&InWorld);
	ViewExtension->SetState(Params.Effective(), SimulationTime, Diagram);
}

void UBlackHoleSubsystem::Deinitialize()
{
	ViewExtension.Reset();
	Super::Deinitialize();
}

void UBlackHoleSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	SimulationTime += Params.TimeRate * DeltaTime;
	if (ViewExtension)
	{
		ViewExtension->SetState(Params.Effective(), SimulationTime, Diagram);
	}
	TickCapture();
}

TStatId UBlackHoleSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBlackHoleSubsystem, STATGROUP_Tickables);
}

void UBlackHoleSubsystem::SetParams(const FBlackHoleParams& InParams)
{
	Params = InParams.Sanitized();
}

int32 UBlackHoleSubsystem::GetAccumulatedSamples() const
{
	return ViewExtension ? ViewExtension->GetAccumulatedSamples() : 0;
}

void UBlackHoleSubsystem::RequestCapture(const FString& Path, int32 NumFrames, bool bShowUI, bool bQuitAfterwards)
{
	Capture = FCapture{ Path, FMath::Max(1, NumFrames), bShowUI, bQuitAfterwards };
}

void UBlackHoleSubsystem::TickCapture()
{
	if (!Capture)
	{
		return;
	}

	--Capture->FramesLeft;
	if (Capture->FramesLeft == 0)
	{
		FScreenshotRequest::RequestScreenshot(Capture->Path, Capture->bShowUI, false);
		UE_LOG(LogBlackHole, Display, TEXT("Captura solicitada: %s"), *Capture->Path);
	}
	if (Capture->FramesLeft <= -QuitDelayFrames)
	{
		const bool bQuit = Capture->bQuitAfterwards;
		Capture.Reset();
		if (bQuit)
		{
			FPlatformMisc::RequestExit(false);
		}
	}
}
