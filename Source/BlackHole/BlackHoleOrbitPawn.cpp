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
	GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->OnClockAdvanced.AddUObject(this, &ABlackHoleOrbitPawn::AdvanceMotion);
	SetInclination(Orbit.Inclination);
}

void ABlackHoleOrbitPawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	HandleMouse();
	if (Orbit.Distance < GetMinDistance())
	{
		SetDistance(Orbit.Distance); // Ha cambiado el espín o el movimiento.
	}
	ApplyBlackHoleLook(Camera->PostProcessSettings,
		GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->GetVisibleParams(), IsDiagramMode());
}

double ABlackHoleOrbitPawn::GetFieldOfView() const
{
	return Camera->FieldOfView;
}

double ABlackHoleOrbitPawn::GetMinDistance() const
{
	const FBlackHoleParams& Params = GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->GetParams();
	return IsDiagramMode() || Params.CameraMotion == ECameraMotion::Still
		? MinDistance
		: CameraMotion::MinRadius(Params.CameraMotion, Orbit.Phase.Tilt, Params.Spin);
}

double ABlackHoleOrbitPawn::GetLocalSpeed() const
{
	const FBlackHoleParams& Params = GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->GetParams();
	const FOrbit& Observer = IsDiagramMode() ? ObserverOrbit : Orbit;
	const double Radius = FMath::Max(Observer.Distance, CameraMotion::MinRadius(Params.CameraMotion, Observer.Phase.Tilt, Params.Spin));
	return CameraMotion::LocalVelocity(Params.CameraMotion, Radius, Observer.Phase, Params.Spin).Length();
}

double ABlackHoleOrbitPawn::GetClockRate() const
{
	const FBlackHoleParams& Params = GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->GetParams();
	const FOrbit& Observer = IsDiagramMode() ? ObserverOrbit : Orbit;
	const double Radius = FMath::Max(Observer.Distance, CameraMotion::MinRadius(Params.CameraMotion, Observer.Phase.Tilt, Params.Spin));
	return CameraMotion::ClockRate(Params.CameraMotion, Radius, Observer.Phase, Params.Spin);
}

void ABlackHoleOrbitPawn::AdvanceMotion(double DeltaTime)
{
	const FBlackHoleParams& Params = GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->GetParams();
	if (IsDiagramMode() || !Params.bCameraTravels || Params.CameraMotion == ECameraMotion::Still || Orbit.Distance < GetMinDistance())
	{
		return;
	}
	const CameraMotion::FPoint Next = CameraMotion::Advance(Params.CameraMotion, { Orbit.Distance, 0.0, Orbit.Phase }, Params.Spin, DeltaTime);
	Orbit.Distance = Next.Radius;
	Orbit.Phase = Next.Phase;
	Orbit.Inclination = FMath::RadiansToDegrees(Next.Phase.Theta());
	Orbit.Azimuth = FMath::Fmod(Orbit.Azimuth - FMath::RadiansToDegrees(Next.Phi), 360.0); // Unreal es levógiro.
	ApplyOrbit();
}

void ABlackHoleOrbitPawn::SetDistance(double Value)
{
	Orbit.Distance = FMath::Clamp(Value, GetMinDistance(), MaxDistance);
	ApplyOrbit();
}

void ABlackHoleOrbitPawn::SetInclination(double Value)
{
	Orbit.Inclination = FMath::Clamp(Value, PoleMargin, 180.0 - PoleMargin);
	Orbit.Phase = { FMath::DegreesToRadians(Orbit.Inclination), 0.0 };
	Orbit.Distance = FMath::Max(Orbit.Distance, GetMinDistance());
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

void ABlackHoleOrbitPawn::RestoreOrbit(const FOrbit& InOrbit)
{
	Orbit = InOrbit;
	SetDistance(Orbit.Distance);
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
		Observer.Motion = GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->GetParams().CameraMotion;
		Observer.Phase = Orbit.Phase;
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
		if (DX != 0.0f)
		{
			SetAzimuth(Orbit.Azimuth + DX * DegreesPerMouseUnit);
		}
		if (DY != 0.0f)
		{
			SetInclination(Orbit.Inclination + DY * DegreesPerMouseUnit); // Redefine el plano de la órbita.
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
	GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->SetCameraPhase(Orbit.Phase);
}
