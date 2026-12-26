#pragma once

#include "CoreMinimal.h"
#include "Game/NetworkGameMode.h"
#include "GameplayTagContainer.h"
#include "ArenaGameMode.generated.h"

class AGASPlayerState;
class UMatchPlaylistData;
class UTeamMatchComponent;

/**
 * Match rules: teams, spawn at the team PlayerStarts, death, respawn and team deathmatch.
 * The match itself (phases, time, score) is in the UTeamMatchComponent of the GameState: without it the map has no match.
 * Works with every class that can be selected in the lobby.
 * A PlayerStart belongs to a team through its PlayerStartTag: "Team0", "Team1", ...
 */
UCLASS()
class GASEXP_API AArenaGameMode : public ANetworkGameMode
{
	GENERATED_BODY()

public:
	AArenaGameMode();

	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void Logout(AController* Exiting) override;
	virtual void InitGameState() override;
	virtual void PostSeamlessTravel() override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

protected:
	// The room opens again when everyone is back in the lobby
	virtual bool AcceptsNewPlayers() const override { return false; }

	// Rules for a room without a playlist, and for a map started from the editor. Empty: no match, endless play
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arena|Match")
	TObjectPtr<const UMatchPlaylistData> FallbackRules;

	// Runs for new logins and for seamless travel, before the first spawn
	virtual void GenericPlayerInitialization(AController* NewPlayerController) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arena|Teams", meta = (ClampMin = "1", ClampMax = "8"))
	uint8 TeamCount = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arena|Respawn", meta = (ClampMin = "0.05"))
	float FadeOutSeconds = 0.8f;

	// Time from death to the new pawn. Never shorter than the fade out
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arena|Respawn", meta = (ClampMin = "0.1"))
	float RespawnDelaySeconds = 2.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arena|Respawn", meta = (ClampMin = "0.05"))
	float FadeInSeconds = 0.8f;

private:
	// Gameplay delays of the players waiting to respawn
	TMap<TWeakObjectPtr<AController>, FTimerHandle> RespawnTimers;
	TMap<TWeakObjectPtr<AController>, FTimerHandle> HideTimers;

	UPROPERTY(Transient)
	TObjectPtr<UTeamMatchComponent> TeamMatch;

	// Players that cannot fire because of the match phase
	TSet<TWeakObjectPtr<AGASPlayerState>> FireLockedPlayers;

	const UMatchPlaylistData* GetMatchRules() const;
	void TryStartMatch();
	void HandleMatchPhaseChanged(FGameplayTag OldPhase, FGameplayTag NewPhase);
	void HandleMatchFinished();
	void UpdateFireLock(AGASPlayerState* LockedPlayerState);

	void AssignTeam(AGASPlayerState* JoiningPlayerState) const;
	void HandlePlayerDied(AGASPlayerState* DeadPlayerState, AGASPlayerState* KillerPlayerState);
	void HideDeadPawn(TWeakObjectPtr<APawn> DeadPawn) const;
	void RespawnPlayer(TWeakObjectPtr<AController> DeadController);
};
