#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MatchPlaylistData.generated.h"

/**
 * One way to play, for example "TDM 2vs2": room size, map and rules. A new mode size is a new asset, not new code.
 * The asset name identifies the mode online, so rooms of different playlists never mix.
 */
UCLASS(BlueprintType, Const)
class NETFRAMEWORK_API UMatchPlaylistData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|Playlist")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|Playlist")
	FText Description;

	// Empty: the default gameplay map
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|Playlist")
	TSoftObjectPtr<UWorld> MatchMap;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|Playlist", meta = (ClampMin = "1", ClampMax = "8"))
	int32 TeamCount = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|Playlist", meta = (ClampMin = "1"))
	int32 PlayersPerTeam = 2;

	// The first team to reach it wins at once
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|Rules", meta = (ClampMin = "1"))
	int32 ScoreToWin = 25;

	// When it runs out the highest score wins, and equal scores are a draw
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|Rules", meta = (ClampMin = "1", Units = "s"))
	float TimeLimitSeconds = 300.f;

	// Time between the last arrival and the countdown, behind the loading screen: pawns appear and cameras settle
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|Rules", meta = (ClampMin = "0", Units = "s"))
	float PreparationSeconds = 1.5f;

	// Players see the map but cannot move or fire until it ends
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|Rules", meta = (ClampMin = "0.1", Units = "s"))
	float StartCountdownSeconds = 5.f;

	// How long the result stays on screen before going back to the lobby
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|Rules", meta = (ClampMin = "0.1", Units = "s"))
	float ResultSeconds = 8.f;

	UFUNCTION(BlueprintPure, Category = "NetFramework|Playlist")
	int32 GetRequiredPlayers() const { return TeamCount * PlayersPerTeam; }
};
