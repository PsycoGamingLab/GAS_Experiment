#include "Game/TeamMatchComponent.h"

#include "Data/MatchPlaylistData.h"
#include "Engine/World.h"
#include "Game/MatchPhaseTags.h"
#include "Game/NetworkingGameState.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UTeamMatchComponent::UTeamMatchComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UTeamMatchComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTeamMatchComponent, MatchState);
}

void UTeamMatchComponent::BeginPlay()
{
	Super::BeginPlay();

	OwningGameState = Cast<ANetworkingGameState>(GetOwner());
	if (!ensureMsgf(OwningGameState, TEXT("TeamMatchComponent must be on a NetworkingGameState")))
	{
		return;
	}

	OwningGameState->OnPlayerListChanged.AddUniqueDynamic(this, &UTeamMatchComponent::HandlePlayerListChanged);
	HandlePlayerListChanged();

	bIsInitialized = true;
	OnTeamMatchComponent_Initialized.Broadcast();
}

void UTeamMatchComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (OwningGameState)
	{
		OwningGameState->OnPlayerListChanged.RemoveDynamic(this, &UTeamMatchComponent::HandlePlayerListChanged);
	}
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimer);
	}

	Super::EndPlay(EndPlayReason);
}

void UTeamMatchComponent::InitializeMatch(const UMatchPlaylistData* NewRules)
{
	if (!GetOwner()->HasAuthority() || !NewRules)
	{
		return;
	}

	Rules = NewRules;
	MatchState.ScoreToWin = Rules->ScoreToWin;
	MatchState.WinningTeam = INDEX_NONE;
	MatchState.TeamScores.Init(0, Rules->TeamCount);
	EnterPhase(NetMatchTags::Phase_Waiting, 0.f);
}

void UTeamMatchComponent::StartCountdown()
{
	if (!GetOwner()->HasAuthority() || MatchState.Phase != NetMatchTags::Phase_Waiting)
	{
		return;
	}

	if (Rules->PreparationSeconds > 0.f)
	{
		EnterPhase(NetMatchTags::Phase_Preparing, Rules->PreparationSeconds);
	}
	else
	{
		EnterPhase(NetMatchTags::Phase_Countdown, Rules->StartCountdownSeconds);
	}
}

void UTeamMatchComponent::AddTeamScore(int32 TeamIndex, int32 Points)
{
	if (!GetOwner()->HasAuthority() || !IsPlaying() || !MatchState.TeamScores.IsValidIndex(TeamIndex))
	{
		return;
	}

	MatchState.TeamScores[TeamIndex] += Points;
	GetOwner()->ForceNetUpdate();
	OnTeamMatch_ScoreChanged.Broadcast();

	if (MatchState.TeamScores[TeamIndex] >= MatchState.ScoreToWin)
	{
		EndMatch(TeamIndex);
	}
}

bool UTeamMatchComponent::IsPlaying() const
{
	return MatchState.Phase == NetMatchTags::Phase_Playing;
}

bool UTeamMatchComponent::IsInputLocked() const
{
	return MatchState.Phase.IsValid() && !IsPlaying();
}

float UTeamMatchComponent::GetPhaseSecondsRemaining() const
{
	const AGameStateBase* MatchGameState = Cast<AGameStateBase>(GetOwner());
	if (!MatchGameState || MatchState.PhaseEndTime <= 0.0)
	{
		return 0.f;
	}
	return static_cast<float>(FMath::Max(0.0, MatchState.PhaseEndTime - MatchGameState->GetServerWorldTimeSeconds()));
}

int32 UTeamMatchComponent::GetTeamScore(int32 TeamIndex) const
{
	return MatchState.TeamScores.IsValidIndex(TeamIndex) ? MatchState.TeamScores[TeamIndex] : 0;
}

void UTeamMatchComponent::EnterPhase(FGameplayTag NewPhase, float PhaseSeconds)
{
	const FTeamMatchState PreviousState = MatchState;
	MatchState.Phase = NewPhase;
	MatchState.PhaseEndTime = 0.0;

	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(PhaseTimer);
	if (PhaseSeconds > 0.f)
	{
		MatchState.PhaseEndTime = CastChecked<AGameStateBase>(GetOwner())->GetServerWorldTimeSeconds() + PhaseSeconds;
		Timers.SetTimer(PhaseTimer, this, &UTeamMatchComponent::HandlePhaseTimeOver, PhaseSeconds, false);
	}

	GetOwner()->ForceNetUpdate();
	// OnRep functions do not run on the authority
	OnRep_MatchState(PreviousState);
}

void UTeamMatchComponent::HandlePhaseTimeOver()
{
	if (MatchState.Phase == NetMatchTags::Phase_Preparing)
	{
		EnterPhase(NetMatchTags::Phase_Countdown, Rules->StartCountdownSeconds);
	}
	else if (MatchState.Phase == NetMatchTags::Phase_Countdown)
	{
		EnterPhase(NetMatchTags::Phase_Playing, Rules->TimeLimitSeconds);
	}
	else if (MatchState.Phase == NetMatchTags::Phase_Playing)
	{
		EndMatch(FindLeadingTeam());
	}
	else if (MatchState.Phase == NetMatchTags::Phase_Ended)
	{
		OnTeamMatch_Finished.Broadcast();
	}
}

void UTeamMatchComponent::EndMatch(int32 WinningTeam)
{
	MatchState.WinningTeam = WinningTeam;
	EnterPhase(NetMatchTags::Phase_Ended, Rules->ResultSeconds);
}

int32 UTeamMatchComponent::FindLeadingTeam() const
{
	int32 LeadingTeam = INDEX_NONE;
	int32 BestScore = -1;
	for (int32 TeamIndex = 0; TeamIndex < MatchState.TeamScores.Num(); ++TeamIndex)
	{
		if (MatchState.TeamScores[TeamIndex] > BestScore)
		{
			BestScore = MatchState.TeamScores[TeamIndex];
			LeadingTeam = TeamIndex;
		}
		else if (MatchState.TeamScores[TeamIndex] == BestScore)
		{
			LeadingTeam = INDEX_NONE;
		}
	}
	return LeadingTeam;
}

void UTeamMatchComponent::OnRep_MatchState(const FTeamMatchState& PreviousState)
{
	if (PreviousState.TeamScores != MatchState.TeamScores)
	{
		OnTeamMatch_ScoreChanged.Broadcast();
	}

	if (PreviousState.Phase != MatchState.Phase)
	{
		const bool bWasLocked = PreviousState.Phase.IsValid() && PreviousState.Phase != NetMatchTags::Phase_Playing;
		if (bWasLocked != IsInputLocked())
		{
			SetAllPawnsLocked(IsInputLocked());
		}
		OnNetMatchPhaseChanged.Broadcast(PreviousState.Phase, MatchState.Phase);
	}
}

void UTeamMatchComponent::HandlePlayerListChanged()
{
	for (APlayerState* ListedPlayerState : OwningGameState->PlayerArray)
	{
		if (ListedPlayerState)
		{
			ListedPlayerState->OnPawnSet.AddUniqueDynamic(this, &UTeamMatchComponent::HandlePawnSet);
			WatchPawn(ListedPlayerState->GetPawn());
		}
	}
}

void UTeamMatchComponent::HandlePawnSet(APlayerState* Player, APawn* NewPawn, APawn* OldPawn)
{
	WatchPawn(NewPawn);
}

void UTeamMatchComponent::WatchPawn(APawn* WatchedPawn)
{
	if (IsValid(WatchedPawn))
	{
		// Restarting gives a character its movement back, so the lock is applied again after it
		WatchedPawn->ReceiveRestartedDelegate.AddUniqueDynamic(this, &UTeamMatchComponent::HandlePawnRestarted);
		HandlePawnRestarted(WatchedPawn);
	}
}

void UTeamMatchComponent::HandlePawnRestarted(APawn* RestartedPawn)
{
	if (IsInputLocked())
	{
		SetPawnLocked(RestartedPawn, true);
	}
}

void UTeamMatchComponent::SetAllPawnsLocked(bool bLocked) const
{
	const AGameStateBase* MatchGameState = CastChecked<AGameStateBase>(GetOwner());
	for (const APlayerState* ListedPlayerState : MatchGameState->PlayerArray)
	{
		if (APawn* ListedPawn = ListedPlayerState ? ListedPlayerState->GetPawn() : nullptr)
		{
			SetPawnLocked(ListedPawn, bLocked);
		}
	}
}

void UTeamMatchComponent::SetPawnLocked(APawn* LockedPawn, bool bLocked) const
{
	APlayerController* OwningPlayer = LockedPawn->GetController<APlayerController>();
	const bool bIsLocal = OwningPlayer && OwningPlayer->IsLocalController();
	if (bIsLocal)
	{
		if (bLocked)
		{
			LockedPawn->DisableInput(OwningPlayer);
		}
		else
		{
			LockedPawn->EnableInput(OwningPlayer);
		}
	}

	// The server stops the movement too, so a modified client cannot start early.
	// Other players' pawns receive their movement mode by replication
	const ACharacter* LockedCharacter = Cast<ACharacter>(LockedPawn);
	if (LockedCharacter && (bIsLocal || LockedPawn->HasAuthority()))
	{
		UCharacterMovementComponent* Movement = LockedCharacter->GetCharacterMovement();
		if (bLocked)
		{
			Movement->StopMovementImmediately();
			Movement->DisableMovement();
		}
		else
		{
			Movement->SetDefaultMovementMode();
		}
	}
}
