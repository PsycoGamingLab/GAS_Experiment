#pragma once

#include "CoreMinimal.h"
#include "Game/NetworkingGameState.h"
#include "ArenaGameState.generated.h"

class UTeamMatchComponent;

/** GameState of the arena maps: adds the team match to the shared networking GameState. */
UCLASS()
class GASEXP_API AArenaGameState : public ANetworkingGameState
{
	GENERATED_BODY()

public:
	AArenaGameState();

	UFUNCTION(BlueprintPure, Category = "Arena|Match")
	UTeamMatchComponent* GetTeamMatch() const { return TeamMatch; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Arena|Match")
	TObjectPtr<UTeamMatchComponent> TeamMatch;
};
