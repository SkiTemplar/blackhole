#include "GeodesicDiagram.h"

#include "Algo/Count.h"
#include "BlackHoleCoordinates.h"
#include "BlackHoleSubsystem.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "KerrPhysics.h"

using KerrGeodesic::EFate;

namespace
{
	constexpr float RayHalfWidth = 5.0f;
	constexpr float GuideHalfWidth = 3.0f;
	constexpr double FanLateralExtent = 12.0;   // Alcance lateral del abanico a la altura del agujero, en M.

	const FLinearColor HorizonRayColor(1.0f, 0.06f, 0.05f);
	const FLinearColor DiskRayColor(1.0f, 0.26f, 0.015f);
	const FLinearColor SkyRayColor(0.12f, 0.42f, 1.0f);
	const FLinearColor HorizonGridColor(0.22f, 0.22f, 0.25f);
	const FLinearColor DiskGuideColor(0.22f, 0.08f, 0.015f);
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
	bDirty |= Observer.Motion != Params.CameraMotion;
	Observer.Motion = Params.CameraMotion;
	if (bDirty || !(Settings == BuiltSettings))
	{
		Rebuild();
		BuiltSettings = Settings;
		bDirty = false;
	}
}

void AGeodesicDiagram::Rebuild()
{
	Paths = KerrGeodesic::TraceFan(Observer, Settings);

	const TSharedRef<FBlackHoleDiagram, ESPMode::ThreadSafe> Diagram = MakeShared<FBlackHoleDiagram, ESPMode::ThreadSafe>();
	TArray<FBlackHoleLine>& Lines = Diagram->Lines;
	for (const KerrGeodesic::FPath& Path : Paths)
	{
		const FLinearColor Color = RayColor(Path.Fate);
		for (int32 I = 1; I < Path.Points.Num(); ++I)
		{
			AddLine(Lines, Path.Points[I - 1], Path.Points[I], Color, RayHalfWidth);
		}
	}

	AddObserver(Lines);
	AddCircle(Lines, Kerr::PhotonOrbitRadius(Settings.Spin), 0.0, PhotonOrbitColor, GuideHalfWidth);
	AddCircle(Lines, Kerr::PhotonOrbitRadius(-Settings.Spin), 0.0, PhotonOrbitColor, GuideHalfWidth);
	if (Settings.DiskOuterRadius > 0.0)
	{
		constexpr int32 NumRings = 14;
		const double Inner = Kerr::IscoRadius(Settings.Spin);
		for (int32 I = 0; I <= NumRings; ++I)
		{
			AddCircle(Lines, FMath::Lerp(Inner, Settings.DiskOuterRadius, double(I) / NumRings), 0.0, DiskGuideColor, GuideHalfWidth);
		}
	}

	// Paralelos algo por encima de la superficie: dan volumen a una bola completamente negra.
	const double HorizonR = Kerr::HorizonRadius(Settings.Spin);
	constexpr int32 NumParallels = 9;
	for (int32 I = 1; I < NumParallels; ++I)
	{
		AddCircle(Lines, 1.01 * HorizonR, HorizonR * FMath::Cos(UE_DOUBLE_PI * I / NumParallels),
			HorizonGridColor, 0.5f * GuideHalfWidth);
	}
	const double Equatorial = FMath::Sqrt(HorizonR * HorizonR + FMath::Square(Settings.Spin));
	Diagram->HorizonAxes = FVector3f(FVector3d(Equatorial, Equatorial, HorizonR) * BlackHoleCoordinates::UnrealUnitsPerM);

	GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->SetDiagram(Diagram);
}

void AGeodesicDiagram::AddLine(TArray<FBlackHoleLine>& Lines, const FVector3d& Start, const FVector3d& End,
	const FLinearColor& Color, float HalfWidth) const
{
	FBlackHoleLine& Line = Lines.AddDefaulted_GetRef();
	Line.Start = FVector3f(BlackHoleCoordinates::PositionToUnreal(Start));
	Line.End = FVector3f(BlackHoleCoordinates::PositionToUnreal(End));
	Line.Color = Color;
	Line.HalfWidth = HalfWidth;
}

void AGeodesicDiagram::AddCircle(TArray<FBlackHoleLine>& Lines, double CoordinateRadius, double Height,
	const FLinearColor& Color, float HalfWidth) const
{
	// r constante es un esferoide achatado en Kerr-Schild: rho = sqrt(r^2 + a^2) sen(theta), z = r cos(theta).
	constexpr int32 NumSegments = 192;
	const double SinTheta = FMath::Sqrt(FMath::Max(0.0, 1.0 - FMath::Square(Height / CoordinateRadius)));
	const double Rho = FMath::Sqrt(FMath::Square(CoordinateRadius) + FMath::Square(Settings.Spin)) * SinTheta;
	const auto PointAt = [Rho, Height](int32 Index)
	{
		const double Phi = 2.0 * UE_DOUBLE_PI * Index / NumSegments;
		return FVector3d(Rho * FMath::Cos(Phi), Rho * FMath::Sin(Phi), Height);
	};
	for (int32 I = 0; I < NumSegments; ++I)
	{
		AddLine(Lines, PointAt(I), PointAt(I + 1), Color, HalfWidth);
	}
}

void AGeodesicDiagram::AddObserver(TArray<FBlackHoleLine>& Lines) const
{
	constexpr double Size = 1.5;
	const FVector3d Tip = KerrGeodesic::MakeObserverTetrad(Observer, Settings.Spin).Position;
	const FVector3d Base = Tip - Observer.Forward * (2.0 * Size);
	const FVector3d Corners[4] = {
		Base + (Observer.Right + Observer.Up) * Size, Base + (Observer.Right - Observer.Up) * Size,
		Base - (Observer.Right + Observer.Up) * Size, Base - (Observer.Right - Observer.Up) * Size
	};
	for (int32 I = 0; I < 4; ++I)
	{
		AddLine(Lines, Tip, Corners[I], ObserverColor, GuideHalfWidth);
		AddLine(Lines, Corners[I], Corners[(I + 1) % 4], ObserverColor, GuideHalfWidth);
	}
}
