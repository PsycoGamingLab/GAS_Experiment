#include "UI/NetPlayModeWidget.h"

#include "CommonButtonBase.h"
#include "CommonTextBlock.h"
#include "Components/DynamicEntryBox.h"
#include "Data/MatchPlaylistData.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Game/MatchPlaylistSubsystem.h"
#include "NetSessionSubsystem.h"
#include "NetSessionTags.h"
#include "UI/NetPlaylistTileWidget.h"
#include "UI/NetSessionUIText.h"

#define LOCTEXT_NAMESPACE "NetPlayMode"

UNetPlayModeWidget::UNetPlayModeWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bIsBackHandler = true;
}

void UNetPlayModeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	BackButton->OnClicked().AddUObject(this, &ThisClass::HandleBackClicked);
	TitleText->SetText(LOCTEXT("Title", "Play"));
	CreateTiles();
}

void UNetPlayModeWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	const UGameInstance* OwningGameInstance = GetGameInstance();
	SessionSubsystem = OwningGameInstance ? OwningGameInstance->GetSubsystem<UNetSessionSubsystem>() : nullptr;
	if (!SessionSubsystem)
	{
		return;
	}

	SessionSubsystem->OnNetSession_StateChanged.AddUniqueDynamic(this, &ThisClass::HandleSessionStateChanged);
	SessionSubsystem->OnNetSession_Failed.AddUniqueDynamic(this, &ThisClass::HandleSessionFailed);

	// The screen is reused: drop the message of the previous visit
	StatusText->SetText(FText::GetEmpty());
	RefreshFromSessionState();
}

void UNetPlayModeWidget::NativeOnDeactivated()
{
	UnbindSessionEvents();

	Super::NativeOnDeactivated();
}

void UNetPlayModeWidget::NativeDestruct()
{
	UnbindSessionEvents();

	Super::NativeDestruct();
}

bool UNetPlayModeWidget::NativeOnHandleBackAction()
{
	// A running quick match cannot be cancelled: the screen stays until it ends
	return IsQuickMatchRunning() ? true : Super::NativeOnHandleBackAction();
}

UWidget* UNetPlayModeWidget::NativeGetDesiredFocusTarget() const
{
	const TArray<UUserWidget*>& Tiles = TileBox->GetAllEntries();
	if (!Tiles.IsEmpty() && Tiles[0]->GetIsEnabled())
	{
		return Tiles[0];
	}
	return BackButton;
}

void UNetPlayModeWidget::CreateTiles()
{
	TileBox->Reset();
	for (UMatchPlaylistData* Playlist : Playlists)
	{
		if (!Playlist)
		{
			continue;
		}

		UNetPlaylistTileWidget* Tile = TileBox->CreateEntry<UNetPlaylistTileWidget>();
		if (!ensureMsgf(Tile, TEXT("TileBox of %s needs a UNetPlaylistTileWidget entry class"), *GetClass()->GetName()))
		{
			return;
		}

		Tile->SetPlaylist(Playlist, PlaylistImages.FindRef(Playlist));
		Tile->OnClicked().RemoveAll(this);
		Tile->OnClicked().AddUObject(this, &ThisClass::HandlePlaylistClicked, Playlist);
	}
}

void UNetPlayModeWidget::RefreshFromSessionState()
{
	const bool bCanRequest = CanRequestMatch();
	for (UUserWidget* Tile : TileBox->GetAllEntries())
	{
		Tile->SetIsEnabled(bCanRequest);
	}
	BackButton->SetIsEnabled(!IsQuickMatchRunning());

	if (!SessionSubsystem)
	{
		return;
	}

	const FGameplayTag SessionState = SessionSubsystem->GetSessionState();
	if (SessionState == NetSessionTags::State_Creating)
	{
		StatusText->SetText(LOCTEXT("CreatingRoom", "No room found. Creating one..."));
	}
	else if (SessionState == NetSessionTags::State_Searching || SessionState == NetSessionTags::State_Joining)
	{
		StatusText->SetText(LOCTEXT("Looking", "Looking for a match..."));
	}
}

void UNetPlayModeWidget::UnbindSessionEvents()
{
	if (SessionSubsystem)
	{
		SessionSubsystem->OnNetSession_StateChanged.RemoveDynamic(this, &ThisClass::HandleSessionStateChanged);
		SessionSubsystem->OnNetSession_Failed.RemoveDynamic(this, &ThisClass::HandleSessionFailed);
	}
}

bool UNetPlayModeWidget::IsQuickMatchRunning() const
{
	return SessionSubsystem && SessionSubsystem->IsQuickMatchActive();
}

bool UNetPlayModeWidget::CanRequestMatch() const
{
	return SessionSubsystem && SessionSubsystem->GetSessionState() == NetSessionTags::State_Idle
		&& !SessionSubsystem->IsQuickMatchActive();
}

void UNetPlayModeWidget::HandleBackClicked()
{
	DeactivateWidget();
}

void UNetPlayModeWidget::HandlePlaylistClicked(UMatchPlaylistData* Playlist)
{
	const UGameInstance* OwningGameInstance = GetGameInstance();
	UMatchPlaylistSubsystem* PlaylistSubsystem = OwningGameInstance ? OwningGameInstance->GetSubsystem<UMatchPlaylistSubsystem>() : nullptr;
	if (PlaylistSubsystem && CanRequestMatch())
	{
		StatusText->SetText(LOCTEXT("Looking", "Looking for a match..."));
		PlaylistSubsystem->StartQuickMatch(Playlist);
	}
}

void UNetPlayModeWidget::HandleSessionStateChanged(FGameplayTag OldState, FGameplayTag NewState)
{
	RefreshFromSessionState();
}

void UNetPlayModeWidget::HandleSessionFailed(FGameplayTag Operation, FGameplayTag Error, const FString& BackendDetail)
{
	// Quick match is already over here, while the last state change came before that
	RefreshFromSessionState();
	StatusText->SetText(NetSessionUIText::GetFailureText(Error));
}

#undef LOCTEXT_NAMESPACE
