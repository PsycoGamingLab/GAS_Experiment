#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "GameplayTagContainer.h"
#include "TeamMatchComponent.generated.h"

class ANetworkingGameState;
class APawn;
class APlayerState;
class UMatchPlaylistData;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnNetMatchPhaseChanged, FGameplayTag /*OldPhase*/, FGameplayTag /*NewPhase*/);
DECLARE_MULTICAST_DELEGATE(FOnTeamMatchScoreChanged);
DECLARE_MULTICAST_DELEGATE(FOnTeamMatchFinished);
DECLARE_MULTICAST_DELEGATE(FOnTeamMatchComponentInitialized);

/** Replicated as one value, so a client never sees a new phase with the old end time or winner. */
USTRUCT()
struct FTeamMatchState
{
	GENERATED_BODY()

	// Empty while no match rules are active
	UPROPERTY()
	FGameplayTag Phase;

	// Server time at which the phase ends. Zero: no limit
	UPROPERTY()
	double PhaseEndTime = 0.0;

	UPROPERTY()
	int32 ScoreToWin = 0;

	// INDEX_NONE: nobody yet, or a draw once the match has ended
	UPROPERTY()
	int32 WinningTeam = INDEX_NONE;

	UPROPERTY()
	TArray<int32> TeamScores;
};

/**
 * Team match on the GameState: waiting, preparing, countdown, playing, ended, with a score per team.
 * It knows nothing about classes, weapons or abilities: the GameMode adds the points.
 * While input is locked, no pawn of any class can move or use its input.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class NETFRAMEWORK_API UTeamMatchComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTeamMatchComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Server only
	void InitializeMatch(const UMatchPlaylistData* NewRules);
	// Everyone has arrived: a short preparation, then the countdown
	void StartCountdown();
	void AddTeamScore(int32 TeamIndex, int32 Points = 1);

	// From here on GetPhase() is reliable: on clients the first replicated state has arrived
	bool IsInitialized() const { return bIsInitialized; }
	FOnTeamMatchComponentInitialized OnTeamMatchComponent_Initialized;

	FGameplayTag GetPhase() const { return MatchState.Phase; }

	UFUNCTION(BlueprintPure, Category = "NetFramework|Match")
	bool IsPlaying() const;

	// False when there are no match rules
	UFUNCTION(BlueprintPure, Category = "NetFramework|Match")
	bool IsInputLocked() const;

	// Time left in the phase, on the server clock. Zero when the phase has no limit
	UFUNCTION(BlueprintPure, Category = "NetFramework|Match")
	float GetPhaseSecondsRemaining() const;

	UFUNCTION(BlueprintPure, Category = "NetFramework|Match")
	int32 GetTeamCount() const { return MatchState.TeamScores.Num(); }

	UFUNCTION(BlueprintPure, Category = "NetFramework|Match")
	int32 GetTeamScore(int32 TeamIndex) const;

	UFUNCTION(BlueprintPure, Category = "NetFramework|Match")
	int32 GetScoreToWin() const { return MatchState.ScoreToWin; }

	// INDEX_NONE until the match ends, and for a draw
	UFUNCTION(BlueprintPure, Category = "NetFramework|Match")
	int32 GetWinningTeam() const { return MatchState.WinningTeam; }

	// EV-08: server and clients. Late subscribers read GetPhase() first
	FOnNetMatchPhaseChanged OnNetMatchPhaseChanged;

	// Server and clients
	FOnTeamMatchScoreChanged OnTeamMatch_ScoreChanged;

	// Server only: the result has been shown long enough
	FOnTeamMatchFinished OnTeamMatch_Finished;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(ReplicatedUsing = OnRep_MatchState)
	FTeamMatchState MatchState;

	UFUNCTION()
	void OnRep_MatchState(const FTeamMatchState& PreviousState);

	// Server only. Zero seconds: the phase has no limit
	void EnterPhase(FGameplayTag NewPhase, float PhaseSeconds);
	void HandlePhaseTimeOver();
	void EndMatch(int32 WinningTeam);
	int32 FindLeadingTeam() const;

	UFUNCTION()
	void HandlePlayerListChanged();

	UFUNCTION()
	void HandlePawnSet(APlayerState* Player, APawn* NewPawn, APawn* OldPawn);

	UFUNCTION()
	void HandlePawnRestarted(APawn* RestartedPawn);

	void WatchPawn(APawn* WatchedPawn);
	void SetPawnLocked(APawn* LockedPawn, bool bLocked) const;
	void SetAllPawnsLocked(bool bLocked) const;

	UPROPERTY(Transient)
	TObjectPtr<ANetworkingGameState> OwningGameState;

	// Server only
	UPROPERTY(Transient)
	TObjectPtr<const UMatchPlaylistData> Rules;

	bool bIsInitialized = false;

	// Gameplay timer: length of the current phase
	FTimerHandle PhaseTimer;
};
