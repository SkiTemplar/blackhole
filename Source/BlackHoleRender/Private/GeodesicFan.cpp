#include "GeodesicFan.h"

#include "KerrPhysics.h"

namespace
{
	constexpr double PathStepScale = 0.05;
	constexpr int32 MaxPathSteps = 2000;
	constexpr double MinEscapeRadius = 30.0;
}

namespace KerrGeodesic
{
	FPath TracePath(FState State, double Spin, double DiskOuterRadius, double EscapeRadius)
	{
		const double A = -Spin;
		const double Horizon = Kerr::HorizonRadius(Spin);
		const double DiskInnerRadius = Kerr::IscoRadius(Spin);

		FPath Path;
		Path.Points.Add(State.X);
		double MaxLength = StartStepLength(Radius(State.X, A), Spin);
		for (int32 I = 0; I < MaxPathSteps; ++I)
		{
			const FVector3d Previous = State.X;
			State = Step(State, A, FMath::Min(PathStepScale, MaxLength / Radius(Previous, A)));
			MaxLength *= StartStepGrowth;

			if (Previous.Z * State.X.Z < 0.0)
			{
				const FVector3d Hit = FMath::Lerp(Previous, State.X, Previous.Z / (Previous.Z - State.X.Z));
				const double HitRadius = Radius(Hit, A);
				if (HitRadius > DiskInnerRadius && HitRadius < DiskOuterRadius)
				{
					Path.Points.Add(Hit);
					Path.Fate = EFate::Disk;
					return Path;
				}
			}

			Path.Points.Add(State.X);
			const double R = Radius(State.X, A);
			if (R < Horizon)
			{
				Path.Fate = EFate::Horizon;
				return Path;
			}
			if (R > EscapeRadius && R > Radius(Previous, A))
			{
				Path.Fate = EFate::Sky;
				return Path;
			}
		}
		return Path;
	}

	FTetrad MakeObserverTetrad(const FObserver& Observer, double Spin)
	{
		const double R = Observer.Position.Length();
		const double MinR = CameraMotion::MinRadius(Observer.Motion, Observer.Phase.Tilt, Spin);
		return CameraMotion::MakeTetrad(Observer.Motion, Observer.Phase, R < MinR ? Observer.Position * (MinR / R) : Observer.Position,
			Observer.Forward, Observer.Right, Observer.Up, Spin);
	}

	TArray<FPath> TraceFan(const FObserver& Observer, const FFanSettings& Settings)
	{
		const FTetrad Tetrad = MakeObserverTetrad(Observer, Settings.Spin);
		const double EscapeRadius = FMath::Max(MinEscapeRadius, 1.1 * Observer.Position.Length());

		TArray<FPath> Paths;
		Paths.Reserve(Settings.NumRays);
		for (int32 I = 0; I < Settings.NumRays; ++I)
		{
			const double Fraction = Settings.NumRays > 1 ? 2.0 * I / (Settings.NumRays - 1) - 1.0 : 0.0;
			const double Angle = Fraction * Settings.HalfAngle;
			const FVector3d Local(FMath::Cos(Angle),
				FMath::Sin(Angle) * FMath::Cos(Settings.Roll),
				FMath::Sin(Angle) * FMath::Sin(Settings.Roll));
			if (!HasPositiveEnergy(Tetrad, Local))
			{
				continue; // El trazado, normalizado a E = 1, no lo puede seguir.
			}
			Paths.Add(TracePath(MakeRay(Tetrad, Local), Settings.Spin, Settings.DiskOuterRadius, EscapeRadius));
		}
		return Paths;
	}
}
