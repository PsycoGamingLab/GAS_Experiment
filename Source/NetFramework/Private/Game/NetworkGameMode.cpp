// Fill out your copyright notice in the Description page of Project Settings.


#include "Game/NetworkGameMode.h"
#include "Data/MatchPlaylistData.h"
#include "Data/PawnData.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Game/MatchPlaylistSubsystem.h"
#include "Game/NetworkingGameState.h"
#include "GameFramework/GameSession.h"
#include "NetSessionSubsystem.h"
#include "NetSessionTags.h"
#include "Player/NetworkPlayerState.h"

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
	// Nobody joins between the lobby and the end of the match
	SetRoomJoinable(false);
	if (UMatchPlaylistSubsystem* PlaylistSubsystem = GetPlaylistSubsystem())
	{
		PlaylistSubsystem->ExpectedPlayers = GetNumPlayers();
	}

	const UMatchPlaylistData* Playlist = GetActivePlaylist();
	const FString MatchMap = Playlist && !Playlist->MatchMap.IsNull() ? Playlist->MatchMap.GetLongPackageName() : TEXT("/Game/Maps/TestGamePlay_LV");
	GetWorld()->ServerTravel(MatchMap + TEXT("?listen"));
}

bool ANetworkGameMode::HasRequiredPlayers()
{
	const UMatchPlaylistData* Playlist = GetActivePlaylist();
	return !Playlist || GetNumPlayers() >= Playlist->GetRequiredPlayers();
}

void ANetworkGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// Refuses the extra player when two of them take the last place together
	const UMatchPlaylistData* Playlist = GetActivePlaylist();
	if (Playlist && GameSession)
	{
		GameSession->MaxPlayers = Playlist->GetRequiredPlayers();
	}
}

void ANetworkGameMode::HandleDisconnect(UWorld* InWorld, UNetDriver* NetDriver)
{
	// The engine event is shared by the whole process: in the editor another window losing its connection
	// would abort this match, and an aborted match refuses every later travel
	if (InWorld == GetWorld())
	{
		Super::HandleDisconnect(InWorld, NetDriver);
	}
}

void ANetworkGameMode::PostSeamlessTravel()
{
	Super::PostSeamlessTravel();
	SetRoomJoinable(AcceptsNewPlayers());
}

UMatchPlaylistSubsystem* ANetworkGameMode::GetPlaylistSubsystem() const
{
	const UGameInstance* OwningGameInstance = GetGameInstance();
	return OwningGameInstance ? OwningGameInstance->GetSubsystem<UMatchPlaylistSubsystem>() : nullptr;
}

void ANetworkGameMode::InitGameState()
{
	Super::InitGameState();

	const UMatchPlaylistData* Playlist = GetActivePlaylist();
	ANetworkingGameState* RoomGameState = GetGameState<ANetworkingGameState>();
	if (Playlist && RoomGameState)
	{
		RoomGameState->RequiredPlayers = Playlist->GetRequiredPlayers();
	}
}

const UMatchPlaylistData* ANetworkGameMode::GetActivePlaylist() const
{
	const UMatchPlaylistSubsystem* PlaylistSubsystem = GetPlaylistSubsystem();
	return PlaylistSubsystem ? PlaylistSubsystem->GetActivePlaylist() : nullptr;
}

void ANetworkGameMode::SetRoomJoinable(bool bJoinable) const
{
	const UGameInstance* OwningGameInstance = GetGameInstance();
	UNetSessionSubsystem* SessionSubsystem = OwningGameInstance ? OwningGameInstance->GetSubsystem<UNetSessionSubsystem>() : nullptr;
	// No session when a map is started directly from the editor
	if (SessionSubsystem && SessionSubsystem->GetSessionState() == NetSessionTags::State_InSession)
	{
		SessionSubsystem->SetJoinable(bJoinable);
	}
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
