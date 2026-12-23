#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "BlackHoleGameMode.generated.h"

class SBlackHolePanel;

/** Cursor visible, panel de parámetros y atajos de teclado. */
UCLASS()
class BLACKHOLE_API ABlackHolePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ABlackHolePlayerController();

	void SetPanelVisible(bool bVisible);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;

private:
	void TogglePanel();
	void ToggleDiagram();
	void TogglePause();
	void SaveCapture();
	void ToggleScientific();

	TSharedPtr<SBlackHolePanel> Panel;
	double TimeRateBeforePause = 0.0;
};

UCLASS()
class BLACKHOLE_API ABlackHoleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABlackHoleGameMode();
};
