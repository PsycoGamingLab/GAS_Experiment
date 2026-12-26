#pragma once

#include "CoreMinimal.h"
#include "Game/NetworkGameMode.h"
#include "ArenaGameMode.generated.h"

class AGASPlayerState;

/**
 * Match rules: teams, spawn at the team PlayerStarts, death and respawn.
 * A PlayerStart belongs to a team through its PlayerStartTag: "Team0", "Team1", ...
 */
UCLASS()
class GASEXP_API AArenaGameMode : public ANetworkGameMode
{
	GENERATED_BODY()

public:
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void Logout(AController* Exiting) override;

protected:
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

	void AssignTeam(AGASPlayerState* JoiningPlayerState) const;
	void HandlePlayerDied(AGASPlayerState* DeadPlayerState);
	void HideDeadPawn(TWeakObjectPtr<APawn> DeadPawn) const;
	void RespawnPlayer(TWeakObjectPtr<AController> DeadController);
};
