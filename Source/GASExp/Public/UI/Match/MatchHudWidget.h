#pragma once

#include "CommonUserWidget.h"
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MatchHudWidget.generated.h"

class AArenaGameState;
class AGameStateBase;
class APawn;
class UCommonTextBlock;
class UImage;
class UOverheadHealthTheme;
class UTeamMatchComponent;

/**
 * Pure view of the team match: waiting, countdown, scores and clock, result.
 * Shows nothing on a map without match rules.
 */
UCLASS(Abstract)
class GASEXP_API UMatchHudWidget : public UCommonUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// Team colors, shared with the overhead health bars
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arena|UI")
	TObjectPtr<UOverheadHealthTheme> TeamTheme;

	// How long "GO!" stays on screen
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arena|UI", meta = (ClampMin = "0", Units = "s"))
	float GoTextSeconds = 0.8f;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> WaitingPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> WaitingText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> CountdownPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> CountdownText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ScorePanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> OwnTeamText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> OwnScoreText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> OwnTeamMarker;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> EnemyTeamText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> EnemyScoreText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> EnemyTeamMarker;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> ClockText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> ScoreToWinText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ResultPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> ResultText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> ResultScoreText;

private:
	void AttachToGameState(AGameStateBase* NewGameState);
	void DetachFromGameState();
	void HandleGameStateSet(AGameStateBase* NewGameState);
	void HandleMatchPhaseChanged(FGameplayTag OldPhase, FGameplayTag NewPhase);
	void RefreshView();
	void RefreshSeconds();
	void RefreshTeamMarker(UImage* TeamMarker, int32 TeamIndex) const;

	// INDEX_NONE while the local player or its team is not known yet
	int32 GetLocalTeamIndex() const;
	// With more than two teams: the best of the other teams
	int32 FindOpposingTeamIndex(int32 OwnTeamIndex) const;

	UFUNCTION()
	void HandlePlayerListChanged();

	UFUNCTION()
	void HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void HandlePlayerStateReady();

	UPROPERTY(Transient)
	TObjectPtr<AArenaGameState> ArenaState;

	UPROPERTY(Transient)
	TObjectPtr<UTeamMatchComponent> TeamMatch;

	int32 DisplayedSeconds = INDEX_NONE;
	float GoSecondsRemaining = 0.f;
};
