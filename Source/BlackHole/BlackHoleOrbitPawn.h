#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "BlackHoleOrbitPawn.generated.h"

class UCameraComponent;

/** Cámara que orbita el agujero negro. Arrastrar con el ratón gira; la rueda acerca y aleja. */
UCLASS()
class BLACKHOLE_API ABlackHoleOrbitPawn : public APawn
{
	GENERATED_BODY()

public:
	static constexpr double MinDistance = 2.5;
	static constexpr double MaxDistance = 200.0;

	ABlackHoleOrbitPawn();

	virtual void Tick(float DeltaTime) override;

	/** Radio de Boyer-Lindquist de la cámara, en unidades de G M / c^2. */
	double GetDistance() const { return Distance; }
	/** Ángulo con el eje de giro, en grados: 0 = polo, 90 = plano del disco. */
	double GetInclination() const { return Inclination; }
	double GetFieldOfView() const;

	void SetDistance(double Value);
	void SetInclination(double Value);
	void SetAzimuth(double Value);
	void SetFieldOfView(double Value);

protected:
	virtual void BeginPlay() override;

private:
	void HandleMouse();
	void ApplyOrbit();

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

	double Distance = 42.0;
	double Inclination = 80.0;
	double Azimuth = 0.0;
};
