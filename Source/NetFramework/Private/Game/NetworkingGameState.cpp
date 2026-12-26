// Fill out your copyright notice in the Description page of Project Settings.

#include "Game/NetworkingGameState.h"

#include "Game/NetworkGameMode.h"
#include "Net/UnrealNetwork.h"
#include "Player/NetworkPlayerState.h"


void ANetworkingGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANetworkingGameState, CountdownEndTime);
	DOREPLIFETIME(ANetworkingGameState, bCountdownActive);
	DOREPLIFETIME(ANetworkingGameState, RequiredPlayers);
}

bool ANetworkingGameState::CheckAllPlayerReady()
{
	//Only Server can check ready players
	if (!HasAuthority())return false;

	ANetworkGameMode* RoomGameMode = GetWorld()->GetAuthGameMode<ANetworkGameMode>();
	if (RoomGameMode && !RoomGameMode->HasRequiredPlayers()) return false;

	for (auto Player : PlayerArray)
	{
		ANetworkPlayerState* PS =Cast<ANetworkPlayerState>(Player);
		if (!PS || PS->LobbyPlayerState != ELobbyPlayerState::EReady)
		{
			UE_LOG(LogTemp,Warning,TEXT("ANetworkingGameState - All player ready FALSE"))
			return false;
		}
	}
	UE_LOG(LogTemp,Warning,TEXT("ANetworkingGameState - All player ready TRUE"))
	return true;
}

void ANetworkingGameState::StartCountdown(float Duration)
{
	if (!HasAuthority()) return;

	CountdownEndTime = GetServerWorldTimeSeconds() + Duration;
	bCountdownActive = true;

	GetWorldTimerManager().SetTimer(CountdownTimerHandle, this, &ANetworkingGameState::OnCountdownFinished, Duration, false);
}

void ANetworkingGameState::CancelCountdown()
{
	if (!HasAuthority()) return;

	bCountdownActive = false;
	CountdownEndTime = 0.f;
	
	GetWorldTimerManager().ClearTimer(CountdownTimerHandle);
}

float ANetworkingGameState::GetRemainingCountdownTime() const
{
	return FMath::Max(0.f, CountdownEndTime - GetServerWorldTimeSeconds());
}

void ANetworkingGameState::OnCountdownFinished()
{
	if (!HasAuthority()) return;

	bCountdownActive = false;

	// Check again, in case someone left or is no longer ready
	if (!CheckAllPlayerReady()) return;
	
	if (ANetworkGameMode* GM = GetWorld()->GetAuthGameMode<ANetworkGameMode>())
	{
		GM->StartMatchTraveler();
	}
}

void ANetworkingGameState::OnPlayerReadyChanged()
{
	if (!HasAuthority()) return;

	if (CheckAllPlayerReady())
	{
		StartCountdown(CountdownDuration);
	}
	else if (bCountdownActive)
	{
		CancelCountdown();
	}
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