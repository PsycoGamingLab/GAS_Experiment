// Fill out your copyright notice in the Description page of Project Settings.


#include "Game/NetworkGameMode.h"
#include "Player/NetworkPlayerState.h"
#include "Data/PawnData.h"

UClass* ANetworkGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	if (InController)
	{
		if (const ANetworkPlayerState* PS = InController->GetPlayerState<ANetworkPlayerState>())
		{
			if (const UPawnData* Data = PS->GetSelectedClass())
			{
				// PawnClass e' soft: si carica solo la classe del personaggio scelto, solo sul server, al momento dello spawn
				if (UClass* Loaded = Data->PawnClass.LoadSynchronous())
				{
					return Loaded;
				}
			}
		}
	}
	// Nessuna selezione (es. PIE diretto sulla mappa di gioco): fallback al DefaultPawnClass del GameMode
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}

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
