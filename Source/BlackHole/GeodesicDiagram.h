#pragma once

#include "CoreMinimal.h"
#include "DiagramPass.h"
#include "GameFramework/Actor.h"
#include "GeodesicFan.h"
#include "GeodesicDiagram.generated.h"

/**
 * Vista externa del trazado: horizonte, disco, órbitas ecuatoriales del fotón y un abanico
 * de rayos que sale del observador. Todo en coordenadas cartesianas de Kerr-Schild.
 */
UCLASS(NotBlueprintable)
class BLACKHOLE_API AGeodesicDiagram : public AActor
{
	GENERATED_BODY()

public:
	static constexpr int32 MinRays = 3;
	static constexpr int32 MaxRays = 151;

	AGeodesicDiagram();

	virtual void Tick(float DeltaTime) override;

	void SetObserver(const KerrGeodesic::FObserver& InObserver, double InMaxHalfAngle);

	double GetRollDegrees() const { return FMath::RadiansToDegrees(Settings.Roll); }
	void SetRollDegrees(double Value);
	int32 GetNumRays() const { return Settings.NumRays; }
	void SetNumRays(int32 Value);

	/** Número de rayos del abanico actual con ese final. */
	int32 CountFate(KerrGeodesic::EFate Fate) const;

private:
	void Rebuild();
	void AddLine(TArray<FBlackHoleLine>& Lines, const FVector3d& Start, const FVector3d& End, const FLinearColor& Color, float HalfWidth) const;
	void AddCircle(TArray<FBlackHoleLine>& Lines, double CoordinateRadius, double Height, const FLinearColor& Color, float HalfWidth) const;
	void AddObserver(TArray<FBlackHoleLine>& Lines) const;

	KerrGeodesic::FObserver Observer;
	KerrGeodesic::FFanSettings Settings;
	KerrGeodesic::FFanSettings BuiltSettings;
	TArray<KerrGeodesic::FPath> Paths;
	bool bDirty = true;
};
