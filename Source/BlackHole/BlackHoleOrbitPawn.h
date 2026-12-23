#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "BlackHoleOrbitPawn.generated.h"

class AGeodesicDiagram;
class UCameraComponent;

/** Cámara que orbita el agujero negro. Arrastrar con el ratón gira; la rueda acerca y aleja. */
UCLASS()
class BLACKHOLE_API ABlackHoleOrbitPawn : public APawn
{
	GENERATED_BODY()

public:
	static constexpr double MinDistance = 2.5;
	static constexpr double MaxDistance = 1000.0;

	ABlackHoleOrbitPawn();

	virtual void Tick(float DeltaTime) override;

	/** Radio de Boyer-Lindquist de la cámara, en unidades de G M / c^2. */
	double GetDistance() const { return Orbit.Distance; }
	/** Ángulo con el eje de giro, en grados: 0 = polo, 90 = plano del disco. */
	double GetInclination() const { return Orbit.Inclination; }
	double GetFieldOfView() const;

	void SetDistance(double Value);
	void SetInclination(double Value);
	void SetAzimuth(double Value);
	void SetFieldOfView(double Value);

	/** Aplica parámetros y encuadre; si estaba en la vista de geodésicas, vuelve a la imagen. */
	void ApplyPreset(const struct FBlackHolePreset& Preset);

	/**
	 * Congela al observador en la posición actual y pasa a verlo desde fuera junto con sus
	 * geodésicas; al desactivarlo, la cámara vuelve a donde estaba.
	 */
	void SetDiagramMode(bool bEnabled);
	bool IsDiagramMode() const { return Diagram != nullptr; }
	AGeodesicDiagram* GetDiagram() const { return Diagram; }

protected:
	virtual void BeginPlay() override;

private:
	void HandleMouse();
	void ApplyOrbit();

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TObjectPtr<AGeodesicDiagram> Diagram;

	struct FOrbit
	{
		double Distance = 65.0;
		double Inclination = 80.0;
		double Azimuth = 0.0;
	};

	FOrbit Orbit;
	FOrbit ObserverOrbit; // Órbita que se recupera al salir de la vista de geodésicas.
};
