#include "Player/NetMainMenuPlayerController.h"

#include "Kismet/GameplayStatics.h"
#include "UI/NetMainMenuWidget.h"

ANetMainMenuPlayerController::ANetMainMenuPlayerController()
{
	bShowMouseCursor = true;
	bAutoManageActiveCameraTarget = false;
}

void ANetMainMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	TArray<AActor*> MenuCameras;
	UGameplayStatics::GetAllActorsWithTag(this, MenuCameraTag, MenuCameras);
	if (!MenuCameras.IsEmpty())
	{
		SetViewTarget(MenuCameras[0]);
	}

	if (MainMenuClass)
	{
		MainMenuWidget = CreateWidget<UNetMainMenuWidget>(this, MainMenuClass);
		MainMenuWidget->AddToViewport();
		MainMenuWidget->ActivateWidget();
	}
}
