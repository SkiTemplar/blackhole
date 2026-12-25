#include "BlackHoleConsole.h"

#include "BlackHole.h"
#include "BlackHoleGameMode.h"
#include "BlackHoleOrbitPawn.h"
#include "BlackHolePresets.h"
#include "BlackHoleSubsystem.h"
#include "Engine/World.h"
#include "GeodesicDiagram.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"

namespace
{
	using FSetter = TFunction<void(FBlackHoleParams&, double)>;

	const TMap<FString, FSetter>& ParamSetters()
	{
		static const TMap<FString, FSetter> Setters = {
			{ TEXT("spin"), [](FBlackHoleParams& P, double V) { P.Spin = V; } },
			{ TEXT("mass"), [](FBlackHoleParams& P, double V) { P.MassSolar = V; } },
			{ TEXT("eddington"), [](FBlackHoleParams& P, double V) { P.EddingtonRatio = V; } },
			{ TEXT("outer"), [](FBlackHoleParams& P, double V) { P.DiskOuterRadius = V; } },
			{ TEXT("timerate"), [](FBlackHoleParams& P, double V) { P.TimeRate = V; } },
			{ TEXT("turbulence"), [](FBlackHoleParams& P, double V) { P.Turbulence = V; } },
			{ TEXT("detail"), [](FBlackHoleParams& P, double V) { P.DiskDetail = V; } },
			{ TEXT("exposure"), [](FBlackHoleParams& P, double V) { P.ExposureEV = V; } },
			{ TEXT("step"), [](FBlackHoleParams& P, double V) { P.StepScale = V; } },
			{ TEXT("maxsteps"), [](FBlackHoleParams& P, double V) { P.MaxSteps = int32(V); } },
			{ TEXT("disk"), [](FBlackHoleParams& P, double V) { P.bShowDisk = V != 0.0; } },
			{ TEXT("shift"), [](FBlackHoleParams& P, double V) { P.bFrequencyShift = V != 0.0; } },
			{ TEXT("limb"), [](FBlackHoleParams& P, double V) { P.bLimbDarkening = V != 0.0; } },
			{ TEXT("sky"), [](FBlackHoleParams& P, double V) { P.bShowSky = V != 0.0; } },
			{ TEXT("real"), [](FBlackHoleParams& P, double V) { P.bRealBrightness = V != 0.0; } },
			{ TEXT("filter"), [](FBlackHoleParams& P, double V) { P.FilterDecades = V; } },
			{ TEXT("jet"), [](FBlackHoleParams& P, double V) { P.JetStrength = V; } },
			{ TEXT("realsky"), [](FBlackHoleParams& P, double V) { P.bRealSky = V != 0.0; } },
			{ TEXT("skyyaw"), [](FBlackHoleParams& P, double V) { P.SkyYaw = V; } },
			{ TEXT("scientific"), [](FBlackHoleParams& P, double V) { P.bScientific = V != 0.0; } },
			{ TEXT("autoexposure"), [](FBlackHoleParams& P, double V) { P.bAutoExposure = V != 0.0; } },
			{ TEXT("bloom"), [](FBlackHoleParams& P, double V) { P.BloomStrength = V; } },
			{ TEXT("grading"), [](FBlackHoleParams& P, double V) { P.Grading = V; } },
			{ TEXT("grain"), [](FBlackHoleParams& P, double V) { P.Grain = V; } },
			{ TEXT("gas"), [](FBlackHoleParams& P, double V) { P.bThickGas = V != 0.0; } },
			{ TEXT("gasdensity"), [](FBlackHoleParams& P, double V) { P.GasDensity = V; } },
			{ TEXT("gasthickness"), [](FBlackHoleParams& P, double V) { P.GasThickness = V; } },
			{ TEXT("gastemperature"), [](FBlackHoleParams& P, double V) { P.GasTemperature = V; } },
			{ TEXT("gasbeta"), [](FBlackHoleParams& P, double V) { P.GasBeta = V; } },
			{ TEXT("telescope"), [](FBlackHoleParams& P, double V) { P.bTelescopeView = V != 0.0; } },
			{ TEXT("beam"), [](FBlackHoleParams& P, double V) { P.BeamWidth = V; } },
			{ TEXT("motion"), [](FBlackHoleParams& P, double V) { P.CameraMotion = ECameraMotion(FMath::Clamp(FMath::RoundToInt32(V), 0, 2)); } },
			{ TEXT("travel"), [](FBlackHoleParams& P, double V) { P.bCameraTravels = V != 0.0; } },
			{ TEXT("silhouette"), [](FBlackHoleParams& P, double V) { P.bSilhouette = V != 0.0; } },
		};
		return Setters;
	}

	bool SetCameraValue(UWorld* World, const FString& Name, double Value)
	{
		ABlackHoleOrbitPawn* Pawn = Cast<ABlackHoleOrbitPawn>(UGameplayStatics::GetPlayerPawn(World, 0));
		if (!Pawn)
		{
			return false;
		}
		if (Name == TEXT("distance")) { Pawn->SetDistance(Value); return true; }
		if (Name == TEXT("inclination")) { Pawn->SetInclination(Value); return true; }
		if (Name == TEXT("azimuth")) { Pawn->SetAzimuth(Value); return true; }
		if (Name == TEXT("fov")) { Pawn->SetFieldOfView(Value); return true; }
		if (Name == TEXT("geodesics")) { Pawn->SetDiagramMode(Value != 0.0); return true; }
		if (AGeodesicDiagram* Diagram = Pawn->GetDiagram())
		{
			if (Name == TEXT("roll")) { Diagram->SetRollDegrees(Value); return true; }
			if (Name == TEXT("rays")) { Diagram->SetNumRays(FMath::RoundToInt32(Value)); return true; }
		}
		return false;
	}

	void SetValues(const TArray<FString>& Args, UWorld* World)
	{
		UBlackHoleSubsystem* Subsystem = World ? World->GetSubsystem<UBlackHoleSubsystem>() : nullptr;
		if (!Subsystem)
		{
			UE_LOG(LogBlackHole, Error, TEXT("bh.Set: no hay simulación en marcha."));
			return;
		}

		FBlackHoleParams Params = Subsystem->GetParams();
		TArray<BlackHoleConsole::FCameraValue> CameraValues; // Después de los parámetros: su distancia mínima depende de ellos.
		for (const FString& Arg : Args)
		{
			FString Name;
			FString Text;
			double Value = 0.0;
			if (!Arg.Split(TEXT("="), &Name, &Text) || !LexTryParseString(Value, *Text))
			{
				UE_LOG(LogBlackHole, Error, TEXT("bh.Set: se esperaba nombre=valor y llegó '%s'."), *Arg);
				continue;
			}
			Name.ToLowerInline();
			if (const FSetter* Setter = ParamSetters().Find(Name))
			{
				(*Setter)(Params, Value);
			}
			else
			{
				CameraValues.Emplace(Name, Value);
			}
		}
		Subsystem->SetParams(Params);
		if (ABlackHoleOrbitPawn* Pawn = Cast<ABlackHoleOrbitPawn>(UGameplayStatics::GetPlayerPawn(World, 0)))
		{
			Pawn->SetDistance(Pawn->GetDistance()); // El espín o el movimiento nuevos pueden exigir apartarla ya.
		}
		for (const auto& [Name, Value] : BlackHoleConsole::SortCameraValues(CameraValues))
		{
			if (!SetCameraValue(World, Name, Value))
			{
				UE_LOG(LogBlackHole, Error, TEXT("bh.Set: parámetro desconocido '%s'."), *Name);
			}
		}
	}

	void SelectPreset(const TArray<FString>& Args, UWorld* World)
	{
		ABlackHoleOrbitPawn* Pawn = Cast<ABlackHoleOrbitPawn>(UGameplayStatics::GetPlayerPawn(World, 0));
		const FBlackHolePreset* Preset = Args.IsEmpty() ? nullptr : BlackHolePresets::Find(Args[0]);
		if (!Pawn || !Preset)
		{
			const FString Ids = FString::JoinBy(BlackHolePresets::All(), TEXT(" | "), [](const FBlackHolePreset& P) { return P.Id; });
			UE_LOG(LogBlackHole, Error, TEXT("Uso: bh.Preset <%s>"), *Ids);
			return;
		}
		Pawn->ApplyPreset(*Preset);
	}

	void CaptureImage(const TArray<FString>& Args, UWorld* World)
	{
		UBlackHoleSubsystem* Subsystem = World ? World->GetSubsystem<UBlackHoleSubsystem>() : nullptr;
		if (!Subsystem || Args.IsEmpty())
		{
			UE_LOG(LogBlackHole, Error, TEXT("Uso: bh.Capture <fichero.png> [fotogramas] [ui] [quit]"));
			return;
		}
		const int32 Frames = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1;
		Subsystem->RequestCapture(FPaths::ConvertRelativePathToFull(Args[0]), Frames,
			Args.Contains(TEXT("ui")), Args.Contains(TEXT("quit")));
	}

	void RecordFilm(const TArray<FString>& Args, UWorld* World)
	{
		UBlackHoleSubsystem* Subsystem = World ? World->GetSubsystem<UBlackHoleSubsystem>() : nullptr;
		if (!Subsystem || Args.Num() < 3)
		{
			UE_LOG(LogBlackHole, Error, TEXT("Uso: bh.Film <carpeta> <fotogramas> <muestras> [nombre=desde:hasta ...] [quit]"));
			return;
		}
		FBlackHoleFilm Film;
		Film.Folder = FPaths::ConvertRelativePathToFull(Args[0]);
		Film.NumFrames = FMath::Max(1, FCString::Atoi(*Args[1]));
		Film.SamplesPerFrame = FMath::Max(1, FCString::Atoi(*Args[2]));
		for (int32 I = 3; I < Args.Num(); ++I)
		{
			if (Args[I] == TEXT("quit"))
			{
				Film.bQuitAfterwards = true;
			}
			else if (const TOptional<FBlackHoleFilmTrack> Track = FBlackHoleFilmTrack::Parse(Args[I]))
			{
				Film.Tracks.Add(*Track);
			}
			else
			{
				UE_LOG(LogBlackHole, Error, TEXT("bh.Film: se esperaba nombre=desde:hasta y llegó '%s'."), *Args[I]);
				return;
			}
		}
		ABlackHoleOrbitPawn* Pawn = Cast<ABlackHoleOrbitPawn>(UGameplayStatics::GetPlayerPawn(World, 0));
		const TWeakObjectPtr<ABlackHoleOrbitPawn> WeakPawn = Pawn;
		const ABlackHoleOrbitPawn::FOrbit Start = Pawn ? Pawn->GetOrbit() : ABlackHoleOrbitPawn::FOrbit();
		Subsystem->StartFilm(Film, [Tracks = Film.Tracks, WeakWorld = TWeakObjectPtr<UWorld>(World)](double Alpha)
		{
			TArray<FString> Values;
			for (const FBlackHoleFilmTrack& Track : Tracks)
			{
				if (Track.AppliesAt(Alpha))
				{
					Values.Add(FString::Printf(TEXT("%s=%.9f"), *Track.Name, Track.Evaluate(Alpha)));
				}
			}
			SetValues(Values, WeakWorld.Get());
		}, [WeakPawn, Start]
		{
			// La cámara vuelve a su sitio: repetir la orden da la misma toma.
			if (ABlackHoleOrbitPawn* Orbiter = WeakPawn.Get())
			{
				Orbiter->RestoreOrbit(Start);
			}
		});
	}

	FAutoConsoleCommandWithWorldAndArgs FilmCommand(
		TEXT("bh.Film"),
		TEXT("Graba una toma a 30 fps: bh.Film <carpeta> <fotogramas> <muestras> [nombre=desde:hasta ...] [quit]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RecordFilm));

	FAutoConsoleCommandWithWorldAndArgs SetCommand(
		TEXT("bh.Set"),
		TEXT("Cambia parámetros: bh.Set spin=0.9 distance=40 inclination=80 ..."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetValues));

	FAutoConsoleCommandWithWorldAndArgs PresetCommand(
		TEXT("bh.Preset"),
		TEXT("Aplica un preajuste: bh.Preset m87"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SelectPreset));

	FAutoConsoleCommandWithWorldAndArgs CaptureCommand(
		TEXT("bh.Capture"),
		TEXT("Guarda una captura tras acumular: bh.Capture <fichero.png> [fotogramas] [ui] [quit]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CaptureImage));
}

TArray<BlackHoleConsole::FCameraValue> BlackHoleConsole::SortCameraValues(const TArray<FCameraValue>& Values)
{
	TArray<FCameraValue> Result;
	int32 FirstDistance = INDEX_NONE; // La primera desde el último cambio de cámara.
	for (const FCameraValue& Value : Values)
	{
		if (Value.Key == TEXT("inclination") && FirstDistance != INDEX_NONE)
		{
			Result.Insert(Value, FirstDistance++);
			continue;
		}
		if (Value.Key == TEXT("geodesics"))
		{
			FirstDistance = INDEX_NONE;
		}
		else if (Value.Key == TEXT("distance") && FirstDistance == INDEX_NONE)
		{
			FirstDistance = Result.Num();
		}
		Result.Add(Value);
	}
	return Result;
}
