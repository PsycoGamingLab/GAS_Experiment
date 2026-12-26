#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MatchPlaylistSubsystem.generated.h"

class UMatchPlaylistData;
class UNetSessionSubsystem;

/**
 * Remembers the playlist of the room across maps and starts quick match.
 * The rules of a room are those of its host: on a client that joined, the value here is not used.
 */
UCLASS()
class NETFRAMEWORK_API UMatchPlaylistSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// Joins a room of this playlist that still has space, or creates one
	UFUNCTION(BlueprintCallable, Category = "NetFramework|Playlist")
	void StartQuickMatch(const UMatchPlaylistData* Playlist);

	// Null in a room created without a playlist
	UFUNCTION(BlueprintPure, Category = "NetFramework|Playlist")
	const UMatchPlaylistData* GetActivePlaylist() const { return ActivePlaylist; }

	// Players who left the lobby for the match map: the match waits for them. Server only
	int32 ExpectedPlayers = 0;

private:
	UFUNCTION()
	void HandleSessionStateChanged(FGameplayTag OldState, FGameplayTag NewState);

	UPROPERTY(Transient)
	TObjectPtr<UNetSessionSubsystem> SessionSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<const UMatchPlaylistData> ActivePlaylist;
};
