#include "UI/Match/MatchHudWidget.h"

#include "CommonTextBlock.h"
#include "Components/Image.h"
#include "Engine/World.h"
#include "Game/ArenaGameState.h"
#include "Game/MatchPhaseTags.h"
#include "Game/TeamMatchComponent.h"
#include "GameFramework/PlayerController.h"
#include "GASPlayerState.h"
#include "Player/NetworkPlayerController.h"
#include "UI/OverheadHealthTheme.h"

#define LOCTEXT_NAMESPACE "MatchHud"

void UMatchHudWidget::NativeConstruct()
{
	Super::NativeConstruct();

	WaitingText->SetText(LOCTEXT("Waiting", "Waiting for players..."));

	// On clients the GameState and the PlayerState can arrive after this widget
	if (UWorld* World = GetWorld())
	{
		World->GameStateSetEvent.AddUObject(this, &ThisClass::HandleGameStateSet);
		AttachToGameState(World->GetGameState());
	}
	if (APlayerController* LocalPlayerOwner = GetOwningPlayer())
	{
		LocalPlayerOwner->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::HandlePossessedPawnChanged);
		if (ANetworkPlayerController* NetworkPlayerOwner = Cast<ANetworkPlayerController>(LocalPlayerOwner))
		{
			NetworkPlayerOwner->OnPlayerStateReady.AddUniqueDynamic(this, &ThisClass::HandlePlayerStateReady);
		}
	}

	RefreshView();
}

void UMatchHudWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GameStateSetEvent.RemoveAll(this);
	}
	if (APlayerController* LocalPlayerOwner = GetOwningPlayer())
	{
		LocalPlayerOwner->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePossessedPawnChanged);
		if (ANetworkPlayerController* NetworkPlayerOwner = Cast<ANetworkPlayerController>(LocalPlayerOwner))
		{
			NetworkPlayerOwner->OnPlayerStateReady.RemoveDynamic(this, &ThisClass::HandlePlayerStateReady);
		}
	}
	DetachFromGameState();

	Super::NativeDestruct();
}

void UMatchHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Display only: the clock of the current phase and the short "GO!"
	if (GoSecondsRemaining > 0.f)
	{
		GoSecondsRemaining -= InDeltaTime;
		if (GoSecondsRemaining <= 0.f)
		{
			RefreshView();
		}
	}
	RefreshSeconds();
}

void UMatchHudWidget::AttachToGameState(AGameStateBase* NewGameState)
{
	DetachFromGameState();

	ArenaState = Cast<AArenaGameState>(NewGameState);
	TeamMatch = ArenaState ? ArenaState->GetTeamMatch() : nullptr;
	if (!TeamMatch)
	{
		return;
	}

	TeamMatch->OnNetMatchPhaseChanged.AddUObject(this, &ThisClass::HandleMatchPhaseChanged);
	TeamMatch->OnTeamMatch_ScoreChanged.AddUObject(this, &ThisClass::RefreshView);
	ArenaState->OnPlayerListChanged.AddUniqueDynamic(this, &ThisClass::HandlePlayerListChanged);
	HandlePlayerListChanged();
}

void UMatchHudWidget::DetachFromGameState()
{
	if (TeamMatch)
	{
		TeamMatch->OnNetMatchPhaseChanged.RemoveAll(this);
		TeamMatch->OnTeamMatch_ScoreChanged.RemoveAll(this);
	}
	if (ArenaState)
	{
		ArenaState->OnPlayerListChanged.RemoveDynamic(this, &ThisClass::HandlePlayerListChanged);
		for (APlayerState* ListedPlayerState : ArenaState->PlayerArray)
		{
			if (AGASPlayerState* TeamPlayerState = Cast<AGASPlayerState>(ListedPlayerState))
			{
				TeamPlayerState->OnGASPlayerState_TeamChanged.RemoveAll(this);
			}
		}
	}
	TeamMatch = nullptr;
	ArenaState = nullptr;
}

void UMatchHudWidget::HandleGameStateSet(AGameStateBase* NewGameState)
{
	AttachToGameState(NewGameState);
	RefreshView();
}

void UMatchHudWidget::HandlePlayerListChanged()
{
	if (!ArenaState)
	{
		return;
	}

	// Every listed player is watched: the local one may not be linked to its controller yet
	for (APlayerState* ListedPlayerState : ArenaState->PlayerArray)
	{
		if (AGASPlayerState* TeamPlayerState = Cast<AGASPlayerState>(ListedPlayerState))
		{
			TeamPlayerState->OnGASPlayerState_TeamChanged.RemoveAll(this);
			TeamPlayerState->OnGASPlayerState_TeamChanged.AddUObject(this, &ThisClass::RefreshView);
		}
	}
	RefreshView();
}

void UMatchHudWidget::HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	RefreshView();
}

void UMatchHudWidget::HandlePlayerStateReady()
{
	RefreshView();
}

void UMatchHudWidget::HandleMatchPhaseChanged(FGameplayTag OldPhase, FGameplayTag NewPhase)
{
	const bool bMatchJustStarted = OldPhase == NetMatchTags::Phase_Countdown && NewPhase == NetMatchTags::Phase_Playing;
	GoSecondsRemaining = bMatchJustStarted ? GoTextSeconds : 0.f;
	RefreshView();
}

void UMatchHudWidget::RefreshView()
{
	const FGameplayTag Phase = TeamMatch ? TeamMatch->GetPhase() : FGameplayTag();
	const bool bIsWaiting = Phase == NetMatchTags::Phase_Waiting;
	const bool bIsCountdown = Phase == NetMatchTags::Phase_Countdown;
	const bool bIsPlaying = Phase == NetMatchTags::Phase_Playing;
	const bool bHasEnded = Phase == NetMatchTags::Phase_Ended;
	const bool bShowsGo = bIsPlaying && GoSecondsRemaining > 0.f;

	const auto ShowWhen = [](UWidget* Panel, bool bVisible)
	{
		Panel->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	};
	ShowWhen(WaitingPanel, bIsWaiting);
	ShowWhen(CountdownPanel, bIsCountdown || bShowsGo);
	ShowWhen(ScorePanel, bIsPlaying);
	ShowWhen(ResultPanel, bHasEnded);

	if (bShowsGo)
	{
		CountdownText->SetText(LOCTEXT("Go", "GO!"));
	}

	// Written again by RefreshSeconds
	DisplayedSeconds = INDEX_NONE;
	RefreshSeconds();

	if (!bIsPlaying && !bHasEnded)
	{
		return;
	}

	const int32 LocalTeamIndex = GetLocalTeamIndex();
	const int32 OwnTeamIndex = LocalTeamIndex != INDEX_NONE ? LocalTeamIndex : 0;
	const int32 OpposingTeamIndex = FindOpposingTeamIndex(OwnTeamIndex);
	const int32 OwnScore = TeamMatch->GetTeamScore(OwnTeamIndex);
	const int32 OpposingScore = TeamMatch->GetTeamScore(OpposingTeamIndex);

	if (LocalTeamIndex != INDEX_NONE)
	{
		OwnTeamText->SetText(LOCTEXT("YourTeam", "Your team"));
		EnemyTeamText->SetText(LOCTEXT("EnemyTeam", "Enemy"));
	}
	else
	{
		const FText TeamNumberFormat = LOCTEXT("TeamNumber", "Team {Number}");
		FFormatNamedArguments OwnArguments;
		OwnArguments.Add(TEXT("Number"), OwnTeamIndex + 1);
		OwnTeamText->SetText(FText::Format(TeamNumberFormat, OwnArguments));
		FFormatNamedArguments OpposingArguments;
		OpposingArguments.Add(TEXT("Number"), OpposingTeamIndex + 1);
		EnemyTeamText->SetText(FText::Format(TeamNumberFormat, OpposingArguments));
	}

	OwnScoreText->SetText(FText::AsNumber(OwnScore));
	EnemyScoreText->SetText(FText::AsNumber(OpposingScore));
	RefreshTeamMarker(OwnTeamMarker, OwnTeamIndex);
	RefreshTeamMarker(EnemyTeamMarker, OpposingTeamIndex);

	FFormatNamedArguments TargetArguments;
	TargetArguments.Add(TEXT("Score"), TeamMatch->GetScoreToWin());
	ScoreToWinText->SetText(FText::Format(LOCTEXT("ScoreToWin", "First to {Score}"), TargetArguments));

	if (!bHasEnded)
	{
		return;
	}

	const int32 WinningTeam = TeamMatch->GetWinningTeam();
	if (WinningTeam == INDEX_NONE)
	{
		ResultText->SetText(LOCTEXT("Draw", "Draw"));
	}
	else if (LocalTeamIndex == INDEX_NONE)
	{
		ResultText->SetText(LOCTEXT("MatchOver", "Match over"));
	}
	else
	{
		ResultText->SetText(WinningTeam == LocalTeamIndex ? LOCTEXT("Victory", "Victory") : LOCTEXT("Defeat", "Defeat"));
	}

	FFormatNamedArguments ScoreArguments;
	ScoreArguments.Add(TEXT("OwnScore"), OwnScore);
	ScoreArguments.Add(TEXT("EnemyScore"), OpposingScore);
	ResultScoreText->SetText(FText::Format(LOCTEXT("FinalScore", "{OwnScore} - {EnemyScore}"), ScoreArguments));
}

void UMatchHudWidget::RefreshSeconds()
{
	if (!TeamMatch)
	{
		return;
	}

	const bool bIsCountdown = TeamMatch->GetPhase() == NetMatchTags::Phase_Countdown;
	if (!bIsCountdown && !TeamMatch->IsPlaying())
	{
		return;
	}

	// The countdown never shows zero: at zero the match starts
	const int32 SecondsLeft = FMath::Max(FMath::CeilToInt32(TeamMatch->GetPhaseSecondsRemaining()), bIsCountdown ? 1 : 0);
	if (SecondsLeft == DisplayedSeconds)
	{
		return;
	}
	DisplayedSeconds = SecondsLeft;

	FFormatNamedArguments Arguments;
	if (bIsCountdown)
	{
		Arguments.Add(TEXT("Seconds"), SecondsLeft);
		CountdownText->SetText(FText::Format(LOCTEXT("Countdown", "The match starts in {Seconds}"), Arguments));
	}
	else
	{
		FNumberFormattingOptions TwoDigits;
		TwoDigits.MinimumIntegralDigits = 2;
		Arguments.Add(TEXT("Minutes"), SecondsLeft / 60);
		Arguments.Add(TEXT("Seconds"), FText::AsNumber(SecondsLeft % 60, &TwoDigits));
		ClockText->SetText(FText::Format(LOCTEXT("Clock", "{Minutes}:{Seconds}"), Arguments));
	}
}

void UMatchHudWidget::RefreshTeamMarker(UImage* TeamMarker, int32 TeamIndex) const
{
	if (TeamTheme)
	{
		TeamMarker->SetColorAndOpacity(TeamTheme->TeamColors.IsValidIndex(TeamIndex) ? TeamTheme->TeamColors[TeamIndex] : TeamTheme->NeutralColor);
	}
}

int32 UMatchHudWidget::GetLocalTeamIndex() const
{
	const APlayerController* LocalPlayerOwner = GetOwningPlayer();
	const AGASPlayerState* LocalPlayerState = LocalPlayerOwner ? LocalPlayerOwner->GetPlayerState<AGASPlayerState>() : nullptr;
	if (!LocalPlayerState || LocalPlayerState->GetTeamId() == AGASPlayerState::NoTeam)
	{
		return INDEX_NONE;
	}
	return LocalPlayerState->GetTeamId();
}

int32 UMatchHudWidget::FindOpposingTeamIndex(int32 OwnTeamIndex) const
{
	int32 OpposingTeamIndex = OwnTeamIndex == 0 ? 1 : 0;
	for (int32 TeamIndex = 0; TeamIndex < TeamMatch->GetTeamCount(); ++TeamIndex)
	{
		if (TeamIndex != OwnTeamIndex && TeamMatch->GetTeamScore(TeamIndex) > TeamMatch->GetTeamScore(OpposingTeamIndex))
		{
			OpposingTeamIndex = TeamIndex;
		}
	}
	return OpposingTeamIndex;
}

#undef LOCTEXT_NAMESPACE
