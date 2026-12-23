#include "BlackHoleSubsystem.h"

#include "BlackHole.h"
#include "BlackHoleViewExtension.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"

namespace
{
	/** Margen para que la captura termine de escribirse antes de cerrar. */
	constexpr int32 QuitDelayFrames = 30;
	/** Fotogramas previos a una toma: cargan el cielo y asientan la exposición automática. */
	constexpr int32 FilmWarmUpFrames = 120;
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
	if (FilmState)
	{
		TickFilm();
	}
	else
	{
		SimulationTime += Params.TimeRate * DeltaTime;
	}
	if (ViewExtension)
	{
		FBlackHoleParams Visible = Params.Effective();
		if (FilmState)
		{
			Visible.TimeRate = 0.0; // Con el tiempo detenido, el fotograma acumula todas sus muestras.
		}
		ViewExtension->SetState(Visible, SimulationTime, Diagram);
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

void UBlackHoleSubsystem::StartFilm(const FBlackHoleFilm& InFilm, TFunction<void(double)> ApplyFrame)
{
	FilmState = FFilmState{ InFilm, MoveTemp(ApplyFrame), SimulationTime, 0, -FilmWarmUpFrames };
	FilmState->ApplyFrame(0.0);
}

void UBlackHoleSubsystem::TickFilm()
{
	FFilmState& State = *FilmState;
	const FBlackHoleFilm& Film = State.Film;
	if (State.Frame >= Film.NumFrames)
	{
		if (++State.Sample > QuitDelayFrames)
		{
			const bool bQuit = Film.bQuitAfterwards;
			UE_LOG(LogBlackHole, Display, TEXT("Toma terminada: %d fotogramas en %s"), Film.NumFrames, *Film.Folder);
			FilmState.Reset();
			if (bQuit)
			{
				FPlatformMisc::RequestExit(false);
			}
		}
		return;
	}

	if (State.Sample == 0)
	{
		State.ApplyFrame(Film.AlphaAt(State.Frame));
		SimulationTime = State.StartTime + State.Frame * Params.TimeRate / Film.FramesPerSecond;
		if (ViewExtension)
		{
			ViewExtension->ResetAccumulation();
		}
	}
	if (++State.Sample == Film.SamplesPerFrame)
	{
		FScreenshotRequest::RequestScreenshot(Film.PathAt(State.Frame), false, false);
		++State.Frame;
		State.Sample = 0;
	}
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
