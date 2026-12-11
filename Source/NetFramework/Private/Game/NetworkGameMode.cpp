// Fill out your copyright notice in the Description page of Project Settings.


#include "Game/NetworkGameMode.h"

ANetworkGameMode::ANetworkGameMode()
{
	bUseSeamlessTravel = true;
}

void ANetworkGameMode::StartMatchTraveler()
{
	GetWorld()->ServerTravel(TEXT("/Game/Maps/TestGamePlay_LV?listen"));
}

void ANetworkGameMode::GetSeamlessTravelActorList(bool bToTransition, TArray<AActor*>& ActorList)
{
	Super::GetSeamlessTravelActorList(bToTransition, ActorList);
}

void ANetworkGameMode::HandleSeamlessTravelPlayer(AController*& C)
{
	Super::HandleSeamlessTravelPlayer(C);
}
