// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Lobby/PreviewStage.h"
#include "LobbyPlayerController.generated.h"

class APreviewStage;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPLayerStateReady);
/**
 * 
 */
UCLASS()
class NETFRAMEWORK_API ALobbyPlayerController : public APlayerController
{
	GENERATED_BODY()
	
	public:
	UPROPERTY(BlueprintAssignable)
	FOnPLayerStateReady OnPLayerStateReady;
	UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="PreviewStage")
	TSubclassOf<APreviewStage> PreviewStage;
	UPROPERTY(EditAnywhere, BlueprintReadOnly,Category="PreviewStage")
	FTransform PreviewStageTransform;
	
	UFUNCTION(BlueprintCallable, Category = "PreviewStage")
	APreviewStage* GetPreviewSpawnedStage() {return SpawnedStage;}
	
	
	ALobbyPlayerController();

	UFUNCTION()
	virtual void ReceivedPlayer() override;

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void OnRep_PlayerState() override;
	
private:
	bool bPreviewStageInitialized = false;

	UPROPERTY()
	TObjectPtr<APreviewStage> SpawnedStage;

	void ApplyPreviewViewTarget();
};
