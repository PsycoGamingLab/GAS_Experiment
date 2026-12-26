// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "Utilities/NetworkingTypes.h"
#include "NetCharacterSelectWidget.generated.h"

class AGameStateBase;
class ANetworkingGameState;
class UCommonTextBlock;
class UPawnData;

/**
 * Base class of the character select screen. Pure view: it shows the lobby ready state
 * and the name of the character selected by the local player.
 */
UCLASS(Abstract)
class NETFRAMEWORK_API UNetCharacterSelectWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UNetCharacterSelectWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	// Format of the team counter. Arguments: {ReadyCount}, {PlayerCount}
	UPROPERTY(EditDefaultsOnly, Category = "Lobby|Text")
	FText TeamStatusFormat;

	// Format of the room counter. Arguments: {Current}, {Required}
	UPROPERTY(EditDefaultsOnly, Category = "Lobby|Text")
	FText RequiredPlayersFormat;

	UPROPERTY(EditDefaultsOnly, Category = "Lobby|Text")
	FText ChoosingStatus;

	UPROPERTY(EditDefaultsOnly, Category = "Lobby|Text")
	FText ReadyStatus;

private:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> TeamStatusText;

	// Why the match does not start yet: hidden when the room has no fixed number of players
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> RequiredPlayersText;

	// Status of the local player
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> PickingStatusText;

	// Selected character name shown under the lock button
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> PlayerNameText;

	// Selected character name shown in the info panel
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> NameText;

	TWeakObjectPtr<ANetworkingGameState> BoundGameState;
	FDelegateHandle GameStateSetHandle;

	void BindToGameState(AGameStateBase* NewGameState);

	// Binds to every listed player, then refreshes the texts
	UFUNCTION()
	void HandlePlayerListChanged();

	UFUNCTION()
	void HandleLobbyPlayerStateChanged(ELobbyPlayerState NewLobbyPlayerState);

	UFUNCTION()
	void HandleSelectedClassChanged(const UPawnData* NewSelectedClass);

	void RefreshTexts();
};
