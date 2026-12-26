#include "Game/ArenaGameState.h"

#include "Game/TeamMatchComponent.h"

AArenaGameState::AArenaGameState()
{
	TeamMatch = CreateDefaultSubobject<UTeamMatchComponent>(TEXT("TeamMatch"));
}
