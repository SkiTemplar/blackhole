#include "BlackHoleOrbitPawn.h"

#include "BlackHoleCoordinates.h"
#include "BlackHoleLook.h"
#include "BlackHolePresets.h"
#include "BlackHoleSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GeodesicDiagram.h"

namespace
{
	constexpr double DegreesPerMouseUnit = 1.5;
	constexpr double ZoomPerNotch = 1.08;
	constexpr double DiagramAzimuthOffset = -115.0; // Deja al observador a la izquierda, lejos del panel.
	constexpr double DiagramInclination = 68.0;
	constexpr double DiagramDistanceFactor = 1.9;
	constexpr double MinDiagramDistance = 25.0;
	constexpr double PoleMargin = 0.1; // Grados; evita la dirección «arriba» indefinida.
}

ABlackHoleOrbitPawn::ABlackHoleOrbitPawn()
{
	PrimaryActorTick.bCanEverTick = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	RootComponent = Camera;
	Camera->SetFieldOfView(50.0f);
}

void ABlackHoleOrbitPawn::BeginPlay()
{
	Super::BeginPlay();
	ApplyOrbit();
}

void ABlackHoleOrbitPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	HandleMouse();
	ApplyBlackHoleLook(Camera->PostProcessSettings,
		GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->GetParams().Effective(), IsDiagramMode());
}

double ABlackHoleOrbitPawn::GetFieldOfView() const
{
	return Camera->FieldOfView;
}

void ABlackHoleOrbitPawn::SetDistance(double Value)
{
	Orbit.Distance = FMath::Clamp(Value, MinDistance, MaxDistance);
	ApplyOrbit();
}

void ABlackHoleOrbitPawn::SetInclination(double Value)
{
	Orbit.Inclination = FMath::Clamp(Value, PoleMargin, 180.0 - PoleMargin);
	ApplyOrbit();
}

void ABlackHoleOrbitPawn::SetAzimuth(double Value)
{
	Orbit.Azimuth = FMath::Fmod(Value, 360.0);
	ApplyOrbit();
}

void ABlackHoleOrbitPawn::SetFieldOfView(double Value)
{
	Camera->SetFieldOfView(float(FMath::Clamp(Value, 5.0, 120.0)));
}

void ABlackHoleOrbitPawn::ApplyPreset(const FBlackHolePreset& Preset)
{
	SetDiagramMode(false);
	UBlackHoleSubsystem* Subsystem = GetWorld()->GetSubsystem<UBlackHoleSubsystem>();
	Subsystem->SetParams(BlackHolePresets::Apply(Subsystem->GetParams(), Preset));
	SetFieldOfView(Preset.FieldOfView);
	SetInclination(Preset.Inclination);
	SetDistance(Preset.Distance);
}

void ABlackHoleOrbitPawn::SetDiagramMode(bool bEnabled)
{
	if (bEnabled == IsDiagramMode())
	{
		return;
	}

	if (bEnabled)
	{
		KerrGeodesic::FObserver Observer;
		Observer.Position = BlackHoleCoordinates::PositionToPhysical(GetActorLocation());
		Observer.Forward = BlackHoleCoordinates::DirectionToPhysical(GetActorForwardVector());
		Observer.Right = BlackHoleCoordinates::DirectionToPhysical(GetActorRightVector());
		Observer.Up = BlackHoleCoordinates::DirectionToPhysical(GetActorUpVector());
		Diagram = GetWorld()->SpawnActor<AGeodesicDiagram>();
		Diagram->SetObserver(Observer, FMath::DegreesToRadians(0.5 * GetFieldOfView()));

		ObserverOrbit = Orbit;
		Orbit.Azimuth += DiagramAzimuthOffset;
		Orbit.Inclination = DiagramInclination;
		Orbit.Distance = FMath::Clamp(Orbit.Distance * DiagramDistanceFactor, MinDiagramDistance, MaxDistance);
	}
	else
	{
		Diagram->Destroy();
		Diagram = nullptr;
		GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->SetDiagram(nullptr);
		Orbit = ObserverOrbit;
	}
	ApplyOrbit();
}

void ABlackHoleOrbitPawn::HandleMouse()
{
	const APlayerController* Player = Cast<APlayerController>(GetController());
	if (!Player)
	{
		return;
	}

	if (Player->IsInputKeyDown(EKeys::LeftMouseButton))
	{
		float DX = 0.0f;
		float DY = 0.0f;
		Player->GetInputMouseDelta(DX, DY);
		if (DX != 0.0f || DY != 0.0f)
		{
			SetAzimuth(Orbit.Azimuth + DX * DegreesPerMouseUnit);
			SetInclination(Orbit.Inclination + DY * DegreesPerMouseUnit);
		}
	}
	if (Player->WasInputKeyJustPressed(EKeys::MouseScrollUp))
	{
		SetDistance(Orbit.Distance / ZoomPerNotch);
	}
	if (Player->WasInputKeyJustPressed(EKeys::MouseScrollDown))
	{
		SetDistance(Orbit.Distance * ZoomPerNotch);
	}
}

void ABlackHoleOrbitPawn::ApplyOrbit()
{
	const double Theta = FMath::DegreesToRadians(Orbit.Inclination);
	const double Phi = FMath::DegreesToRadians(Orbit.Azimuth);
	const FVector Direction(
		FMath::Sin(Theta) * FMath::Cos(Phi), FMath::Sin(Theta) * FMath::Sin(Phi), FMath::Cos(Theta));
	SetActorLocationAndRotation(
		Direction * Orbit.Distance * BlackHoleCoordinates::UnrealUnitsPerM, (-Direction).Rotation());
}
