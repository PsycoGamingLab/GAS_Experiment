// Fill out your copyright notice in the Description page of Project Settings.


#include "Player/NetworkPlayerController.h"

void ANetworkPlayerController::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	OnPlayerStateReady.Broadcast();
}
