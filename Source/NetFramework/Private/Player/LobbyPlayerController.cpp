// Fill out your copyright notice in the Description page of Project Settings.

#include "Player/LobbyPlayerController.h"
#include "Lobby/PreviewStage.h"


ALobbyPlayerController::ALobbyPlayerController()
{
	// Evita che il PlayerCameraManager riporti la vista sul controller/pawn dopo il nostro SetViewTarget
	bAutoManageActiveCameraTarget = false;
}

void ALobbyPlayerController::ApplyPreviewViewTarget()
{
	if (SpawnedStage && GetViewTarget() != SpawnedStage)
	{
		SetViewTargetWithBlend(SpawnedStage, 0.3f, VTBlend_Linear, 0.f, true);
	}
}

void ALobbyPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	ApplyPreviewViewTarget();
}

void ALobbyPlayerController::OnUnPossess()
{
	Super::OnUnPossess();
	ApplyPreviewViewTarget();
}

void ALobbyPlayerController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	OnPLayerStateReady.Broadcast();
}

void ALobbyPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();
	
	if (!IsLocalController() || PreviewStage == nullptr || bPreviewStageInitialized == true) return;
	bPreviewStageInitialized = true;
	
	FActorSpawnParameters SpawnInfo;
	SpawnInfo.Owner = this;
	SpawnInfo.Instigator = GetInstigator();
	
	APreviewStage* Stage = GetWorld()->SpawnActor<APreviewStage>(PreviewStage,PreviewStageTransform, SpawnInfo);
	
	if (Stage == nullptr)
	{
		UE_LOG(LogTemp,Warning,TEXT(" LobbyPlayerController : Failed to spawn Preview Stage"))
		return;
	}
	SpawnedStage = Stage;
	SetViewTargetWithBlend(Stage, 0.3f, VTBlend_Linear, 0.f, true);

	//TO DO: Change and remove timer
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, this, &ALobbyPlayerController::ApplyPreviewViewTarget, 0.5f, false);
}
