#include "Game/ArenaGameMode.h"

#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Data/MatchPlaylistData.h"
#include "EngineUtils.h"
#include "Game/ArenaGameState.h"
#include "Game/MatchPlaylistSubsystem.h"
#include "Game/TeamMatchComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerStart.h"
#include "GASExp.h"
#include "GASPlayerState.h"
#include "NetCombatTypes.h"
#include "NetSessionSettings.h"
#include "TimerManager.h"

AArenaGameMode::AArenaGameMode()
{
	GameStateClass = AArenaGameState::StaticClass();
}

void AArenaGameMode::InitGameState()
{
	Super::InitGameState();

	TeamMatch = GameState ? GameState->FindComponentByClass<UTeamMatchComponent>() : nullptr;
	if (TeamMatch)
	{
		// Resetting the level runs this again
		TeamMatch->OnNetMatchPhaseChanged.RemoveAll(this);
		TeamMatch->OnTeamMatch_Finished.RemoveAll(this);
		TeamMatch->OnNetMatchPhaseChanged.AddUObject(this, &AArenaGameMode::HandleMatchPhaseChanged);
		TeamMatch->OnTeamMatch_Finished.AddUObject(this, &AArenaGameMode::HandleMatchFinished);
		TeamMatch->InitializeMatch(GetMatchRules());
	}
}

const UMatchPlaylistData* AArenaGameMode::GetMatchRules() const
{
	const UMatchPlaylistData* Playlist = GetActivePlaylist();
	return Playlist ? Playlist : FallbackRules.Get();
}

void AArenaGameMode::PostSeamlessTravel()
{
	Super::PostSeamlessTravel();

	// A player lost during the travel must not block the others
	if (UMatchPlaylistSubsystem* PlaylistSubsystem = GetPlaylistSubsystem())
	{
		PlaylistSubsystem->ExpectedPlayers = FMath::Min(PlaylistSubsystem->ExpectedPlayers, GetNumPlayers());
	}
	TryStartMatch();
}

void AArenaGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	TryStartMatch();
}

void AArenaGameMode::TryStartMatch()
{
	// NumPlayers counts only the players who finished loading this map
	const UMatchPlaylistSubsystem* PlaylistSubsystem = GetPlaylistSubsystem();
	const int32 ExpectedPlayers = PlaylistSubsystem ? PlaylistSubsystem->ExpectedPlayers : 0;
	if (TeamMatch && NumPlayers > 0 && NumPlayers >= ExpectedPlayers)
	{
		TeamMatch->StartCountdown();
	}
}

void AArenaGameMode::HandleMatchPhaseChanged(FGameplayTag OldPhase, FGameplayTag NewPhase)
{
	for (APlayerState* ListedPlayerState : GameState->PlayerArray)
	{
		UpdateFireLock(Cast<AGASPlayerState>(ListedPlayerState));
	}
}

void AArenaGameMode::UpdateFireLock(AGASPlayerState* LockedPlayerState)
{
	UAbilitySystemComponent* AbilitySystem = LockedPlayerState ? LockedPlayerState->GetAbilitySystemComponent() : nullptr;
	if (!AbilitySystem || !TeamMatch)
	{
		return;
	}

	// The tag is counted and a dead player holds it too, so each lock is added and removed exactly once
	const bool bIsLocked = FireLockedPlayers.Contains(LockedPlayerState);
	if (TeamMatch->IsInputLocked() && !bIsLocked)
	{
		FireLockedPlayers.Add(LockedPlayerState);
		AbilitySystem->AddLooseGameplayTag(NetCombatTags::State_CannotFire);
	}
	else if (!TeamMatch->IsInputLocked() && bIsLocked)
	{
		FireLockedPlayers.Remove(LockedPlayerState);
		AbilitySystem->RemoveLooseGameplayTag(NetCombatTags::State_CannotFire);
	}
}

void AArenaGameMode::HandleMatchFinished()
{
	const TSoftObjectPtr<UWorld>& LobbyMap = GetDefault<UNetSessionSettings>()->LobbyMap;
	if (LobbyMap.IsNull())
	{
		UE_LOG(LogGASExp, Error, TEXT("LobbyMap is not set in the NetSession settings"));
		return;
	}
	GetWorld()->ServerTravel(LobbyMap.GetLongPackageName() + TEXT("?listen"));
}

void AArenaGameMode::GenericPlayerInitialization(AController* NewPlayerController)
{
	Super::GenericPlayerInitialization(NewPlayerController);

	AGASPlayerState* JoiningPlayerState = NewPlayerController ? NewPlayerController->GetPlayerState<AGASPlayerState>() : nullptr;
	if (!JoiningPlayerState)
	{
		UE_LOG(LogGASExp, Warning, TEXT("ArenaGameMode needs a PlayerState derived from AGASPlayerState"));
		return;
	}

	AssignTeam(JoiningPlayerState);
	UpdateFireLock(JoiningPlayerState);
	JoiningPlayerState->OnGASPlayerState_Died.RemoveAll(this);
	JoiningPlayerState->OnGASPlayerState_Died.AddUObject(this, &AArenaGameMode::HandlePlayerDied);
}

void AArenaGameMode::AssignTeam(AGASPlayerState* JoiningPlayerState) const
{
	if (JoiningPlayerState->GetTeamId() != AGASPlayerState::NoTeam || !GameState)
	{
		return;
	}

	TArray<int32> TeamSizes;
	const UMatchPlaylistData* MatchRules = GetMatchRules();
	TeamSizes.Init(0, FMath::Max<int32>(MatchRules ? MatchRules->TeamCount : TeamCount, 1));
	for (const APlayerState* ListedPlayerState : GameState->PlayerArray)
	{
		const AGASPlayerState* TeamMember = Cast<AGASPlayerState>(ListedPlayerState);
		if (TeamMember && TeamSizes.IsValidIndex(TeamMember->GetTeamId()))
		{
			++TeamSizes[TeamMember->GetTeamId()];
		}
	}

	int32 SmallestTeam = 0;
	for (int32 TeamIndex = 1; TeamIndex < TeamSizes.Num(); ++TeamIndex)
	{
		if (TeamSizes[TeamIndex] < TeamSizes[SmallestTeam])
		{
			SmallestTeam = TeamIndex;
		}
	}
	JoiningPlayerState->SetTeamId(static_cast<uint8>(SmallestTeam));
}

AActor* AArenaGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	const AGASPlayerState* SpawningPlayerState = Player ? Player->GetPlayerState<AGASPlayerState>() : nullptr;
	if (!SpawningPlayerState || SpawningPlayerState->GetTeamId() == AGASPlayerState::NoTeam)
	{
		return Super::ChoosePlayerStart_Implementation(Player);
	}

	const FName TeamTag(*FString::Printf(TEXT("Team%d"), SpawningPlayerState->GetTeamId()));

	// Among the team starts, take the one farthest from every living pawn
	APlayerStart* BestStart = nullptr;
	float BestDistanceSquared = -1.f;
	for (TActorIterator<APlayerStart> StartIterator(GetWorld()); StartIterator; ++StartIterator)
	{
		if (StartIterator->PlayerStartTag != TeamTag)
		{
			continue;
		}

		float NearestPawnDistanceSquared = TNumericLimits<float>::Max();
		for (TActorIterator<APawn> PawnIterator(GetWorld()); PawnIterator; ++PawnIterator)
		{
			if (PawnIterator->GetActorEnableCollision())
			{
				NearestPawnDistanceSquared = FMath::Min(NearestPawnDistanceSquared, static_cast<float>(FVector::DistSquared(PawnIterator->GetActorLocation(), StartIterator->GetActorLocation())));
			}
		}

		if (NearestPawnDistanceSquared > BestDistanceSquared)
		{
			BestDistanceSquared = NearestPawnDistanceSquared;
			BestStart = *StartIterator;
		}
	}

	if (BestStart)
	{
		return BestStart;
	}

	UE_LOG(LogGASExp, Warning, TEXT("No PlayerStart tagged %s in this map"), *TeamTag.ToString());
	return Super::ChoosePlayerStart_Implementation(Player);
}

void AArenaGameMode::HandlePlayerDied(AGASPlayerState* DeadPlayerState, AGASPlayerState* KillerPlayerState)
{
	AController* DeadController = DeadPlayerState ? DeadPlayerState->GetOwningController() : nullptr;
	if (!DeadController || RespawnTimers.Contains(DeadController))
	{
		return;
	}

	// Shells still in flight after the end do not count, and neither do teammates
	if (TeamMatch && TeamMatch->IsPlaying() && KillerPlayerState && KillerPlayerState->GetTeamId() != DeadPlayerState->GetTeamId())
	{
		KillerPlayerState->SetScore(KillerPlayerState->GetScore() + 1.f);
		TeamMatch->AddTeamScore(KillerPlayerState->GetTeamId());
	}

	if (UAbilitySystemComponent* AbilitySystem = DeadPlayerState->GetAbilitySystemComponent())
	{
		AbilitySystem->AddLooseGameplayTag(NetCombatTags::State_CannotFire);
	}

	// Out of the game at once: nothing can hit it and it cannot move
	APawn* DeadPawn = DeadController->GetPawn();
	if (DeadPawn)
	{
		if (const ACharacter* DeadTank = Cast<ACharacter>(DeadPawn))
		{
			DeadTank->GetCharacterMovement()->DisableMovement();
		}
		DeadPawn->SetActorEnableCollision(false);

		FTimerHandle& HideTimer = HideTimers.FindOrAdd(DeadController);
		GetWorldTimerManager().SetTimer(HideTimer, FTimerDelegate::CreateUObject(this, &AArenaGameMode::HideDeadPawn, TWeakObjectPtr<APawn>(DeadPawn)), FadeOutSeconds, false);
	}

	DeadPlayerState->ClientStartRespawnFade(FadeOutSeconds, FadeInSeconds);

	FTimerHandle& RespawnTimer = RespawnTimers.Add(DeadController);
	const float Delay = FMath::Max(RespawnDelaySeconds, FadeOutSeconds + 0.1f);
	GetWorldTimerManager().SetTimer(RespawnTimer, FTimerDelegate::CreateUObject(this, &AArenaGameMode::RespawnPlayer, TWeakObjectPtr<AController>(DeadController)), Delay, false);
}

void AArenaGameMode::HideDeadPawn(TWeakObjectPtr<APawn> DeadPawn) const
{
	if (DeadPawn.IsValid())
	{
		DeadPawn->SetActorHiddenInGame(true);
	}
}

void AArenaGameMode::RespawnPlayer(TWeakObjectPtr<AController> DeadController)
{
	RespawnTimers.Remove(DeadController);
	HideTimers.Remove(DeadController);

	AController* RespawningController = DeadController.Get();
	if (!RespawningController)
	{
		return;
	}

	if (APawn* DeadPawn = RespawningController->GetPawn())
	{
		RespawningController->UnPossess();
		DeadPawn->Destroy();
	}

	if (AGASPlayerState* RespawningPlayerState = RespawningController->GetPlayerState<AGASPlayerState>())
	{
		if (UAbilitySystemComponent* AbilitySystem = RespawningPlayerState->GetAbilitySystemComponent())
		{
			AbilitySystem->RemoveLooseGameplayTag(NetCombatTags::State_CannotFire);
		}
		RespawningPlayerState->RestoreHealth();
	}

	RestartPlayer(RespawningController);
}

void AArenaGameMode::Logout(AController* Exiting)
{
	FTimerHandle PendingTimer;
	if (RespawnTimers.RemoveAndCopyValue(Exiting, PendingTimer))
	{
		GetWorldTimerManager().ClearTimer(PendingTimer);
	}
	if (HideTimers.RemoveAndCopyValue(Exiting, PendingTimer))
	{
		GetWorldTimerManager().ClearTimer(PendingTimer);
	}

	Super::Logout(Exiting);

	if (UMatchPlaylistSubsystem* PlaylistSubsystem = GetPlaylistSubsystem())
	{
		PlaylistSubsystem->ExpectedPlayers = FMath::Min(PlaylistSubsystem->ExpectedPlayers, GetNumPlayers());
	}
	TryStartMatch();
}
