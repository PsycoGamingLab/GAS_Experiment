// Fill out your copyright notice in the Description page of Project Settings.


#include "Player/NetworkPlayerState.h"
#include "Game/NetworkingGameState.h"
#include "Data/PawnData.h"
#include "Net/UnrealNetwork.h"

void ANetworkPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	// FDoRepLifetimeParams SharedParams;
	// SharedParams.bIsPushBased = true;
	//
	// DOREPLIFETIME_WITH_PARAMS_FAST(ThisClass,PawnData,SharedParams);
	
	DOREPLIFETIME(ThisClass,LobbyPlayerState);
}

void ANetworkPlayerState::OnRep_Ready() const
{
	OnLobbyPlayerStateChange.Broadcast(LobbyPlayerState);	
}

void ANetworkPlayerState::SetLobbyPlayerState(ELobbyPlayerState NewLobbyPlayerState)
{
	if (HasAuthority())
	{
		LobbyPlayerState = NewLobbyPlayerState;
		OnRep_Ready();
		if (ANetworkingGameState* NGS =Cast<ANetworkingGameState>(GetWorld()->GetGameState()))
		{
			NGS->OnPlayerReadyChanged();
		}
		return;
	}
	ServerSetLobbyPlayerState(NewLobbyPlayerState);	
}

void ANetworkPlayerState::ServerSetSelectedClass_Implementation(const UPawnData* PawnData)
{
	SetSelectedClass(PawnData);
}

void ANetworkPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);

	if (IsValid(PlayerState))
	{
		if (ANetworkPlayerState* NetworkPlayerState = Cast<ANetworkPlayerState>(PlayerState))
		{
			NetworkPlayerState->SetSelectedClass(SelectedClass);
		}
	}	
}

void ANetworkPlayerState::SetSelectedClass(const UPawnData* PawnData)
{
	if (HasAuthority())
	{
		SelectedClass = PawnData;
		return;
	}
	ServerSetSelectedClass(PawnData);
}


void ANetworkPlayerState::ServerSetLobbyPlayerState_Implementation(ELobbyPlayerState NewLobbyPlayerState)
{
	SetLobbyPlayerState(NewLobbyPlayerState);
}
