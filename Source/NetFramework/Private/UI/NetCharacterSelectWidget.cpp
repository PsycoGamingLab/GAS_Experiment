// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/NetCharacterSelectWidget.h"

#include "CommonTextBlock.h"
#include "Data/PawnData.h"
#include "Engine/World.h"
#include "Game/NetworkingGameState.h"
#include "GameFramework/PlayerController.h"
#include "Player/NetworkPlayerState.h"

#define LOCTEXT_NAMESPACE "NetCharacterSelectWidget"

UNetCharacterSelectWidget::UNetCharacterSelectWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	TeamStatusFormat = LOCTEXT("TeamStatusFormat", "SQUADRA: {ReadyCount} / {PlayerCount} PRONTI");
	RequiredPlayersFormat = LOCTEXT("RequiredPlayersFormat", "Players {Current}/{Required}");
	ChoosingStatus = LOCTEXT("ChoosingStatus", "Sta scegliendo...");
	ReadyStatus = LOCTEXT("ReadyStatus", "Pronto");
}

void UNetCharacterSelectWidget::NativeConstruct()
{
	Super::NativeConstruct();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// On clients the GameState may replicate after the widget is created
	if (AGameStateBase* CurrentGameState = World->GetGameState())
	{
		BindToGameState(CurrentGameState);
	}
	else
	{
		GameStateSetHandle = World->GameStateSetEvent.AddUObject(this, &UNetCharacterSelectWidget::BindToGameState);
	}
}

void UNetCharacterSelectWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GameStateSetEvent.Remove(GameStateSetHandle);
	}

	if (ANetworkingGameState* LobbyGameState = BoundGameState.Get())
	{
		LobbyGameState->OnPlayerListChanged.RemoveAll(this);

		for (APlayerState* ListedPlayer : LobbyGameState->PlayerArray)
		{
			if (ANetworkPlayerState* LobbyPlayer = Cast<ANetworkPlayerState>(ListedPlayer))
			{
				LobbyPlayer->OnLobbyPlayerStateChange.RemoveAll(this);
				LobbyPlayer->OnSelectedClassChanged.RemoveAll(this);
			}
		}
	}

	Super::NativeDestruct();
}

void UNetCharacterSelectWidget::BindToGameState(AGameStateBase* NewGameState)
{
	ANetworkingGameState* LobbyGameState = Cast<ANetworkingGameState>(NewGameState);
	if (!LobbyGameState)
	{
		return;
	}

	BoundGameState = LobbyGameState;
	LobbyGameState->OnPlayerListChanged.AddUniqueDynamic(this, &UNetCharacterSelectWidget::HandlePlayerListChanged);
	HandlePlayerListChanged();
}

void UNetCharacterSelectWidget::HandlePlayerListChanged()
{
	if (const ANetworkingGameState* LobbyGameState = BoundGameState.Get())
	{
		for (APlayerState* ListedPlayer : LobbyGameState->PlayerArray)
		{
			if (ANetworkPlayerState* LobbyPlayer = Cast<ANetworkPlayerState>(ListedPlayer))
			{
				LobbyPlayer->OnLobbyPlayerStateChange.AddUniqueDynamic(this, &UNetCharacterSelectWidget::HandleLobbyPlayerStateChanged);
				LobbyPlayer->OnSelectedClassChanged.AddUniqueDynamic(this, &UNetCharacterSelectWidget::HandleSelectedClassChanged);
			}
		}
	}

	RefreshTexts();
}

void UNetCharacterSelectWidget::HandleLobbyPlayerStateChanged(ELobbyPlayerState NewLobbyPlayerState)
{
	RefreshTexts();
}

void UNetCharacterSelectWidget::HandleSelectedClassChanged(const UPawnData* NewSelectedClass)
{
	RefreshTexts();
}

void UNetCharacterSelectWidget::RefreshTexts()
{
	const ANetworkingGameState* LobbyGameState = BoundGameState.Get();
	if (!LobbyGameState)
	{
		return;
	}

	int32 ReadyCount = 0;
	int32 PlayerCount = 0;
	for (const APlayerState* ListedPlayer : LobbyGameState->PlayerArray)
	{
		if (const ANetworkPlayerState* LobbyPlayer = Cast<ANetworkPlayerState>(ListedPlayer))
		{
			++PlayerCount;
			if (LobbyPlayer->LobbyPlayerState == ELobbyPlayerState::EReady)
			{
				++ReadyCount;
			}
		}
	}

	if (TeamStatusText)
	{
		FFormatNamedArguments FormatArguments;
		FormatArguments.Add(TEXT("ReadyCount"), ReadyCount);
		FormatArguments.Add(TEXT("PlayerCount"), PlayerCount);
		TeamStatusText->SetText(FText::Format(TeamStatusFormat, FormatArguments));
	}

	if (RequiredPlayersText)
	{
		const bool bHasRequiredCount = LobbyGameState->RequiredPlayers > 0;
		RequiredPlayersText->SetVisibility(bHasRequiredCount ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasRequiredCount)
		{
			FFormatNamedArguments RoomArguments;
			RoomArguments.Add(TEXT("Current"), PlayerCount);
			RoomArguments.Add(TEXT("Required"), LobbyGameState->RequiredPlayers);
			RequiredPlayersText->SetText(FText::Format(RequiredPlayersFormat, RoomArguments));
		}
	}

	const APlayerController* LocalPlayerOwner = GetOwningPlayer();
	const ANetworkPlayerState* LocalPlayer = LocalPlayerOwner ? LocalPlayerOwner->GetPlayerState<ANetworkPlayerState>() : nullptr;

	if (PickingStatusText)
	{
		const bool bIsLocalPlayerReady = LocalPlayer && LocalPlayer->LobbyPlayerState == ELobbyPlayerState::EReady;
		PickingStatusText->SetText(bIsLocalPlayerReady ? ReadyStatus : ChoosingStatus);
	}

	// Until a character is selected the designer placeholder stays
	const UPawnData* SelectedCharacter = LocalPlayer ? LocalPlayer->GetSelectedClass() : nullptr;
	if (SelectedCharacter)
	{
		if (PlayerNameText)
		{
			PlayerNameText->SetText(SelectedCharacter->PawnName);
		}
		if (NameText)
		{
			NameText->SetText(SelectedCharacter->PawnName);
		}
	}
}

#undef LOCTEXT_NAMESPACE
