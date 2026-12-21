// Fill out your copyright notice in the Description page of Project Settings.


#include "Player/NetworkPlayerState.h"
#include "Game/NetworkGameMode.h"
#include "Game/NetworkingGameState.h"
#include "Components/PawnAppearanceComponent.h"
#include "Data/PawnData.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"

void ANetworkPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// FDoRepLifetimeParams SharedParams;
	// SharedParams.bIsPushBased = true;
	//
	// DOREPLIFETIME_WITH_PARAMS_FAST(ThisClass,PawnData,SharedParams);

	DOREPLIFETIME(ThisClass,LobbyPlayerState);
	DOREPLIFETIME(ThisClass,SelectedClass);
}

void ANetworkPlayerState::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// The engine broadcasts OnPawnSet on server and clients, whatever the pawn Blueprint is
	OnPawnSet.AddDynamic(this, &ANetworkPlayerState::HandlePawnSet);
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

bool ANetworkPlayerState::ServerSetSelectedClass_Validate(const UPawnData* PawnData)
{
	// Cheap sanity check only: the real authorization (allowed list) is in the implementation
	return PawnData == nullptr || IsValid(PawnData);
}

void ANetworkPlayerState::ServerSetSelectedClass_Implementation(const UPawnData* PawnData)
{
	const ANetworkGameMode* NetworkGameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ANetworkGameMode>() : nullptr;
	if (PawnData == nullptr || (NetworkGameMode && !NetworkGameMode->IsPawnDataSelectable(PawnData)))
	{
		// Rejected: SelectedClass is unchanged, so the client keeps the previous replicated value
		UE_LOG(LogTemp, Warning, TEXT("ANetworkPlayerState - Rejected selected class request from %s"), *GetPlayerName());
		return;
	}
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
		// OnRep functions do not run on the authority, so notify manually
		OnRep_SelectedClass();
		return;
	}
	ServerSetSelectedClass(PawnData);
}

void ANetworkPlayerState::OnRep_SelectedClass()
{
	OnSelectedClassChanged.Broadcast(SelectedClass);
	// The pawn may already be linked to this PlayerState: update its appearance now
	ApplyAppearanceToPawn(GetPawn());
}

void ANetworkPlayerState::HandlePawnSet(APlayerState* Player, APawn* NewPawn, APawn* OldPawn)
{
	// The pawn may arrive after SelectedClass was set (server) or before it replicated (clients)
	ApplyAppearanceToPawn(NewPawn);
}

void ANetworkPlayerState::ApplyAppearanceToPawn(APawn* TargetPawn) const
{
	if (!IsValid(TargetPawn) || SelectedClass == nullptr) return;

	if (UPawnAppearanceComponent* AppearanceComponent = TargetPawn->FindComponentByClass<UPawnAppearanceComponent>())
	{
		AppearanceComponent->ApplyAppearance(SelectedClass);
	}
}


void ANetworkPlayerState::ServerSetLobbyPlayerState_Implementation(ELobbyPlayerState NewLobbyPlayerState)
{
	SetLobbyPlayerState(NewLobbyPlayerState);
}
