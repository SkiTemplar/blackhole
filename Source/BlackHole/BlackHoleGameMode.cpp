#include "BlackHoleGameMode.h"

#include "BlackHoleOrbitPawn.h"
#include "BlackHoleSubsystem.h"
#include "Components/InputComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "SBlackHolePanel.h"

ABlackHolePlayerController::ABlackHolePlayerController()
{
	bShowMouseCursor = true;
}

void ABlackHolePlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));

	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		SAssignNew(Panel, SBlackHolePanel).Controller(this);
		Viewport->AddViewportWidgetContent(Panel.ToSharedRef());
	}
}

void ABlackHolePlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (Viewport && Panel)
	{
		Viewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
	}
	Panel.Reset();
	Super::EndPlay(EndPlayReason);
}

void ABlackHolePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::H, IE_Pressed, this, &ABlackHolePlayerController::TogglePanel);
	InputComponent->BindKey(EKeys::G, IE_Pressed, this, &ABlackHolePlayerController::ToggleDiagram);
	InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &ABlackHolePlayerController::TogglePause);
	InputComponent->BindKey(EKeys::C, IE_Pressed, this, &ABlackHolePlayerController::SaveCapture);
	InputComponent->BindKey(EKeys::F, IE_Pressed, this, &ABlackHolePlayerController::ToggleScientific);
}

void ABlackHolePlayerController::SetPanelVisible(bool bVisible)
{
	if (Panel)
	{
		Panel->SetVisibility(bVisible ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed);
	}
}

void ABlackHolePlayerController::TogglePanel()
{
	SetPanelVisible(Panel && Panel->GetVisibility() == EVisibility::Collapsed);
}

void ABlackHolePlayerController::ToggleDiagram()
{
	if (ABlackHoleOrbitPawn* Orbiter = Cast<ABlackHoleOrbitPawn>(GetPawn()))
	{
		Orbiter->SetDiagramMode(!Orbiter->IsDiagramMode());
	}
}

void ABlackHolePlayerController::TogglePause()
{
	UBlackHoleSubsystem* Subsystem = GetWorld()->GetSubsystem<UBlackHoleSubsystem>();
	FBlackHoleParams Params = Subsystem->GetParams();
	if (Params.TimeRate > 0.0)
	{
		TimeRateBeforePause = Params.TimeRate;
		Params.TimeRate = 0.0;
	}
	else
	{
		Params.TimeRate = TimeRateBeforePause > 0.0 ? TimeRateBeforePause : FBlackHoleParams().TimeRate;
	}
	Subsystem->SetParams(Params);
}

void ABlackHolePlayerController::SaveCapture()
{
	const FString Name = FString::Printf(TEXT("BlackHole_%s.png"), *FDateTime::Now().ToString());
	GetWorld()->GetSubsystem<UBlackHoleSubsystem>()->RequestCapture(
		FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir() / Name), 1, false, false);
}

void ABlackHolePlayerController::ToggleScientific()
{
	UBlackHoleSubsystem* Subsystem = GetWorld()->GetSubsystem<UBlackHoleSubsystem>();
	FBlackHoleParams Params = Subsystem->GetParams();
	Params.bScientific = !Params.bScientific;
	Subsystem->SetParams(Params);
}

ABlackHoleGameMode::ABlackHoleGameMode()
{
	DefaultPawnClass = ABlackHoleOrbitPawn::StaticClass();
	PlayerControllerClass = ABlackHolePlayerController::StaticClass();
}
