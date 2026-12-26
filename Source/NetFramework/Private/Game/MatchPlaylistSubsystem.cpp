#include "Game/MatchPlaylistSubsystem.h"

#include "Data/MatchPlaylistData.h"
#include "NetSessionSubsystem.h"
#include "NetSessionTags.h"

void UMatchPlaylistSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	SessionSubsystem = Collection.InitializeDependency<UNetSessionSubsystem>();
	if (SessionSubsystem)
	{
		SessionSubsystem->OnNetSession_StateChanged.AddUniqueDynamic(this, &UMatchPlaylistSubsystem::HandleSessionStateChanged);
	}
}

void UMatchPlaylistSubsystem::StartQuickMatch(const UMatchPlaylistData* Playlist)
{
	if (!Playlist || !SessionSubsystem)
	{
		return;
	}

	// Set first: with some backends the room can be ready before QuickMatch returns
	if (SessionSubsystem->GetSessionState() == NetSessionTags::State_Idle)
	{
		ActivePlaylist = Playlist;
	}

	FNetHostSessionParams RoomParams;
	RoomParams.MaxPlayers = Playlist->GetRequiredPlayers();
	RoomParams.ModeId = Playlist->GetName();
	SessionSubsystem->QuickMatch(RoomParams);
}

void UMatchPlaylistSubsystem::HandleSessionStateChanged(FGameplayTag OldState, FGameplayTag NewState)
{
	// Back in the menu, or hosting a room without quick match: no playlist
	const bool bLeftRoom = OldState == NetSessionTags::State_Destroying;
	const bool bCustomRoom = NewState == NetSessionTags::State_Creating && !SessionSubsystem->IsQuickMatchActive();
	if (bLeftRoom || bCustomRoom)
	{
		ActivePlaylist = nullptr;
		ExpectedPlayers = 0;
	}
}
