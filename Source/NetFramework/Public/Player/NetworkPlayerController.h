// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NetworkPlayerController.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerStateReady);

/**
 *
 */
UCLASS()
class NETFRAMEWORK_API ANetworkPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	// Scatta sul client quando il PlayerState replicato viene assegnato al controller
	UPROPERTY(BlueprintAssignable)
	FOnPlayerStateReady OnPlayerStateReady;

	virtual void OnRep_PlayerState() override;
};
