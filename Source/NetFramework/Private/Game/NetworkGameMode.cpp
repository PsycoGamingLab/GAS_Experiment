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
				// PawnClass is soft: only the chosen character class is loaded, on the server only, at spawn time
				if (UClass* Loaded = Data->PawnClass.LoadSynchronous())
				{
					return Loaded;
				}
			}
		}
	}
	// No selection (e.g. PIE started directly on the gameplay map): fall back to the GameMode DefaultPawnClass
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}

bool ANetworkGameMode::IsPawnDataSelectable(const UPawnData* PawnData) const
{
	if (!IsValid(PawnData)) return false;

	// No restriction configured: every existing PawnData asset can be selected
	if (SelectablePawnData.IsEmpty()) return true;

	// Compare by asset path so the soft entries are never loaded here
	const FSoftObjectPath RequestedPath(PawnData);
	for (const TSoftObjectPtr<UPawnData>& AllowedPawnData : SelectablePawnData)
	{
		if (AllowedPawnData.ToSoftObjectPath() == RequestedPath) return true;
	}
	return false;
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

bool ANetworkGameMode::ShouldSpawnAtStartSpot(AController* Player)
{
	// Start spots assigned during seamless travel are picked before any pawn exists, so two players can share one.
	// Returning false makes the spot be chosen at spawn time, when the pawns already spawned occupy theirs.
	return false;
}
