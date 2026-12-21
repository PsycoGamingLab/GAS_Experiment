// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "NetworkGameMode.generated.h"

/**
 * 
 */
UCLASS()
class NETFRAMEWORK_API ANetworkGameMode : public AGameMode
{
	GENERATED_BODY()
	
	public:
	
	ANetworkGameMode();
	
	UFUNCTION(BlueprintCallable,Category="NetFramework|Game|NetworkGameMode")
	void StartMatchTraveler();
	
	protected:
	// Usa la PawnClass del PawnData scelto nel PlayerState (copiato col seamless travel via CopyProperties)
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual void GetSeamlessTravelActorList(bool bToTransition, TArray<AActor*>& ActorList) override;
	virtual void HandleSeamlessTravelPlayer(AController*& C) override;
};
