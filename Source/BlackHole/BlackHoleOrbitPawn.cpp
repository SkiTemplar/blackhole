#include "BlackHoleOrbitPawn.h"

#include "BlackHoleViewExtension.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
	constexpr double DegreesPerMouseUnit = 1.5;
	constexpr double ZoomPerNotch = 1.08;
	constexpr double PoleMargin = 0.1; // Grados; evita la dirección «arriba» indefinida.
}

ABlackHoleOrbitPawn::ABlackHoleOrbitPawn()
{
	PrimaryActorTick.bCanEverTick = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	RootComponent = Camera;
	Camera->SetFieldOfView(50.0f);

	// Exposición fija: el brillo lo decide el trazador, no la adaptación automática.
	FPostProcessSettings& Settings = Camera->PostProcessSettings;
	Settings.bOverride_AutoExposureMethod = true;
	Settings.AutoExposureMethod = AEM_Manual;
	Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Settings.AutoExposureApplyPhysicalCameraExposure = false;
	Settings.bOverride_AutoExposureBias = true;
	Settings.AutoExposureBias = 0.0f;
	Settings.bOverride_VignetteIntensity = true;
	Settings.VignetteIntensity = 0.0f;
	Settings.bOverride_BloomIntensity = true;
	Settings.BloomIntensity = 0.5f;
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
}

double ABlackHoleOrbitPawn::GetFieldOfView() const
{
	return Camera->FieldOfView;
}

void ABlackHoleOrbitPawn::SetDistance(double Value)
{
	Distance = FMath::Clamp(Value, MinDistance, MaxDistance);
	ApplyOrbit();
}

void ABlackHoleOrbitPawn::SetInclination(double Value)
{
	Inclination = FMath::Clamp(Value, PoleMargin, 180.0 - PoleMargin);
	ApplyOrbit();
}

void ABlackHoleOrbitPawn::SetAzimuth(double Value)
{
	Azimuth = FMath::Fmod(Value, 360.0);
	ApplyOrbit();
}

void ABlackHoleOrbitPawn::SetFieldOfView(double Value)
{
	Camera->SetFieldOfView(float(FMath::Clamp(Value, 5.0, 120.0)));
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
			SetAzimuth(Azimuth + DX * DegreesPerMouseUnit);
			SetInclination(Inclination + DY * DegreesPerMouseUnit);
		}
	}
	if (Player->WasInputKeyJustPressed(EKeys::MouseScrollUp))
	{
		SetDistance(Distance / ZoomPerNotch);
	}
	if (Player->WasInputKeyJustPressed(EKeys::MouseScrollDown))
	{
		SetDistance(Distance * ZoomPerNotch);
	}
}

void ABlackHoleOrbitPawn::ApplyOrbit()
{
	const double Theta = FMath::DegreesToRadians(Inclination);
	const double Phi = FMath::DegreesToRadians(Azimuth);
	const FVector Direction(
		FMath::Sin(Theta) * FMath::Cos(Phi), FMath::Sin(Theta) * FMath::Sin(Phi), FMath::Cos(Theta));
	SetActorLocationAndRotation(
		Direction * Distance * FBlackHoleViewExtension::UnrealUnitsPerM, (-Direction).Rotation());
}
