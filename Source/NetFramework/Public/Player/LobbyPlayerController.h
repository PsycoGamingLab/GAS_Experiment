// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Player/NetworkPlayerController.h"
#include "Lobby/PreviewStage.h"
#include "LobbyPlayerController.generated.h"

class APreviewStage;

/**
 *
 */
UCLASS()
class NETFRAMEWORK_API ALobbyPlayerController : public ANetworkPlayerController
{
	GENERATED_BODY()

	public:

	ALobbyPlayerController();

	UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="PreviewStage")
	TSubclassOf<APreviewStage> PreviewStage;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="PreviewStage")
	FTransform PreviewStageTransform;
		
	UFUNCTION(BlueprintCallable, Category = "PreviewStage")
	APreviewStage* GetPreviewSpawnedStage() {return SpawnedStage;}

	UFUNCTION()
	virtual void ReceivedPlayer() override;

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void AcknowledgePossession(APawn* PossessedPawn) override;
	virtual void OnRep_Pawn() override;

private:
	bool bPreviewStageInitialized = false;

	UPROPERTY()
	TObjectPtr<APreviewStage> SpawnedStage;

	void ApplyPreviewViewTarget();
};
