#include "GeodesicDiagram.h"

#include "Algo/Count.h"
#include "BlackHoleCoordinates.h"
#include "BlackHoleSubsystem.h"
#include "Components/LineBatchComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "KerrPhysics.h"
#include "UObject/ConstructorHelpers.h"

using KerrGeodesic::EFate;

namespace
{
	constexpr float RayThickness = 12.0f;
	constexpr float GuideThickness = 8.0f;
	constexpr double EngineSphereRadius = 50.0; // cm
	constexpr double FanLateralExtent = 12.0;   // Alcance lateral del abanico a la altura del agujero, en M.

	const FLinearColor HorizonRayColor(1.0f, 0.06f, 0.05f);
	const FLinearColor DiskRayColor(1.0f, 0.55f, 0.08f);
	const FLinearColor SkyRayColor(0.12f, 0.42f, 1.0f);
	const FLinearColor HorizonGridColor(0.22f, 0.22f, 0.25f);
	const FLinearColor DiskGuideColor(0.26f, 0.14f, 0.045f);
	const FLinearColor PhotonOrbitColor(0.10f, 0.65f, 0.35f);
	const FLinearColor ObserverColor(0.9f, 0.9f, 0.9f);

	FLinearColor RayColor(EFate Fate)
	{
		switch (Fate)
		{
		case EFate::Horizon: return HorizonRayColor;
		case EFate::Disk: return DiskRayColor;
		case EFate::Sky: return SkyRayColor;
		default: return FLinearColor(1.0f, 0.0f, 1.0f); // Límite de pasos: debe llamar la atención.
		}
	}
}

AGeodesicDiagram::AGeodesicDiagram()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Lines = CreateDefaultSubobject<ULineBatchComponent>(TEXT("Lines"));
	Lines->SetupAttachment(RootComponent);

	// Sin luces en el nivel, el material por defecto se ve negro: justo lo que es un horizonte.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Horizon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Horizon"));
	Horizon->SetupAttachment(RootComponent);
	Horizon->SetStaticMesh(Sphere.Object);
	Horizon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AGeodesicDiagram::SetObserver(const KerrGeodesic::FObserver& InObserver, double InMaxHalfAngle)
{
	Observer = InObserver;
	Settings.HalfAngle = FMath::Min(InMaxHalfAngle, FMath::Atan(FanLateralExtent / Observer.Position.Length()));
	bDirty = true;
}

void AGeodesicDiagram::SetRollDegrees(double Value)
{
	Settings.Roll = FMath::DegreesToRadians(FMath::Clamp(Value, 0.0, 180.0));
}

void AGeodesicDiagram::SetNumRays(int32 Value)
{
	Settings.NumRays = FMath::Clamp(Value, MinRays, MaxRays);
}

int32 AGeodesicDiagram::CountFate(EFate Fate) const
{
	return Algo::CountIf(Paths, [Fate](const KerrGeodesic::FPath& Path) { return Path.Fate == Fate; });
}

void AGeodesicDiagram::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const FBlackHoleParams& Params = GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->GetParams();
	Settings.Spin = Params.Spin;
	Settings.DiskOuterRadius = Params.bShowDisk ? Params.DiskOuterRadius : 0.0;
	if (bDirty || !(Settings == BuiltSettings))
	{
		Rebuild();
		BuiltSettings = Settings;
		bDirty = false;
	}
}

void AGeodesicDiagram::Rebuild()
{
	Lines->Flush();
	Paths = KerrGeodesic::TraceFan(Observer, Settings);

	TArray<FBatchedLine> Segments;
	for (const KerrGeodesic::FPath& Path : Paths)
	{
		const FLinearColor Color = RayColor(Path.Fate);
		for (int32 I = 1; I < Path.Points.Num(); ++I)
		{
			Segments.Emplace(BlackHoleCoordinates::PositionToUnreal(Path.Points[I - 1]),
				BlackHoleCoordinates::PositionToUnreal(Path.Points[I]), Color, 0.0f, RayThickness, uint8(SDPG_World));
		}
	}
	Lines->DrawLines(Segments);

	DrawHorizon();
	DrawObserver();
	DrawCircle(Kerr::PhotonOrbitRadius(Settings.Spin), 0.0, PhotonOrbitColor, GuideThickness);
	DrawCircle(Kerr::PhotonOrbitRadius(-Settings.Spin), 0.0, PhotonOrbitColor, GuideThickness);
	if (Settings.DiskOuterRadius > 0.0)
	{
		constexpr int32 NumRings = 14;
		const double Inner = Kerr::IscoRadius(Settings.Spin);
		for (int32 I = 0; I <= NumRings; ++I)
		{
			DrawCircle(FMath::Lerp(Inner, Settings.DiskOuterRadius, double(I) / NumRings), 0.0, DiskGuideColor, GuideThickness);
		}
	}
}

void AGeodesicDiagram::DrawCircle(double CoordinateRadius, double Height, const FLinearColor& Color, float Thickness)
{
	// r constante es un esferoide achatado en Kerr-Schild: rho = sqrt(r^2 + a^2) sen(theta), z = r cos(theta).
	constexpr int32 NumSegments = 128;
	const double SinTheta = FMath::Sqrt(FMath::Max(0.0, 1.0 - FMath::Square(Height / CoordinateRadius)));
	const double Rho = FMath::Sqrt(FMath::Square(CoordinateRadius) + FMath::Square(Settings.Spin)) * SinTheta;
	TArray<FBatchedLine> Segments;
	for (int32 I = 0; I < NumSegments; ++I)
	{
		const auto PointAt = [Rho, Height](int32 Index)
		{
			const double Phi = 2.0 * UE_DOUBLE_PI * Index / NumSegments;
			return BlackHoleCoordinates::PositionToUnreal(
				FVector3d(Rho * FMath::Cos(Phi), Rho * FMath::Sin(Phi), Height));
		};
		Segments.Emplace(PointAt(I), PointAt(I + 1), Color, 0.0f, Thickness, uint8(SDPG_World));
	}
	Lines->DrawLines(Segments);
}

void AGeodesicDiagram::DrawHorizon()
{
	const double R = Kerr::HorizonRadius(Settings.Spin);
	const double Equatorial = FMath::Sqrt(R * R + FMath::Square(Settings.Spin));
	const double Scale = BlackHoleCoordinates::UnrealUnitsPerM / EngineSphereRadius;
	Horizon->SetRelativeScale3D(FVector(Equatorial, Equatorial, R) * Scale);

	// Paralelos algo por encima de la superficie: dan volumen a una bola completamente negra.
	constexpr int32 NumParallels = 9;
	for (int32 I = 1; I < NumParallels; ++I)
	{
		DrawCircle(1.01 * R, R * FMath::Cos(UE_DOUBLE_PI * I / NumParallels), HorizonGridColor, 0.5f * GuideThickness);
	}
}

void AGeodesicDiagram::DrawObserver()
{
	constexpr double Size = 1.5;
	const FVector3d Tip = KerrGeodesic::MakeStaticTetrad(
		Observer.Position, Observer.Forward, Observer.Right, Observer.Up, -Settings.Spin).Position;
	const FVector3d Base = Tip - Observer.Forward * (2.0 * Size);
	const FVector3d Corners[4] = {
		Base + (Observer.Right + Observer.Up) * Size, Base + (Observer.Right - Observer.Up) * Size,
		Base - (Observer.Right + Observer.Up) * Size, Base - (Observer.Right - Observer.Up) * Size
	};
	for (int32 I = 0; I < 4; ++I)
	{
		const FVector Corner = BlackHoleCoordinates::PositionToUnreal(Corners[I]);
		Lines->DrawLine(BlackHoleCoordinates::PositionToUnreal(Tip), Corner, ObserverColor, uint8(SDPG_World), GuideThickness, 0.0f);
		Lines->DrawLine(Corner, BlackHoleCoordinates::PositionToUnreal(Corners[(I + 1) % 4]),
			ObserverColor, uint8(SDPG_World), GuideThickness, 0.0f);
	}
}
