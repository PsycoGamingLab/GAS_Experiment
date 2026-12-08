// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LobbyPlayerController.generated.h"

class APreviewStage;
/**
 * 
 */
UCLASS()
class NETFRAMEWORK_API ALobbyPlayerController : public APlayerController
{
	GENERATED_BODY()
	
	public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="PreviewStage")
	TSubclassOf<APreviewStage> PreviewStage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="PreviewStage")
	FTransform PreviewStageTransform;

	
	
	ALobbyPlayerController();

	UFUNCTION()
	virtual void ReceivedPlayer() override;

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	
private:
	bool bPreviewStageInitialized = false;

	UPROPERTY()
	TObjectPtr<APreviewStage> SpawnedStage;

	void ApplyPreviewViewTarget();
};
