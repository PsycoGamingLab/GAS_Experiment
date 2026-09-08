// Fill out your copyright notice in the Description page of Project Settings.

#include "Game/NetworkingGameState.h"

#include "Player/NetworkPlayerState.h"

bool ANetworkingGameState::CheckAllPlayerReady()
{
	//Only Server can check ready players
	if (!HasAuthority())return false;
	
	for (auto Player : PlayerArray)
	{
		if (Cast<ANetworkPlayerState>(Player)->LobbyPlayerState != ELobbyPlayerState::EReady)
			return false;
	}
	return true;
}

void ANetworkingGameState::AddPlayerState(APlayerState* PlayerState)
{
	Super::AddPlayerState(PlayerState);
	OnPlayerListChanged.Broadcast();
}

void ANetworkingGameState::RemovePlayerState(APlayerState* PlayerState)
{
	Super::RemovePlayerState(PlayerState);
	OnPlayerListChanged.Broadcast();
}