#include "UI/NetRoomBrowserWidget.h"

#include "CommonButtonBase.h"
#include "CommonTextBlock.h"
#include "Components/PanelWidget.h"
#include "Engine/GameInstance.h"
#include "Groups/CommonButtonGroupBase.h"
#include "NetSessionSubsystem.h"
#include "NetSessionTags.h"
#include "UI/NetRoomRowWidget.h"
#include "UI/NetSessionUIText.h"

#define LOCTEXT_NAMESPACE "NetRoomBrowser"

UNetRoomBrowserWidget::UNetRoomBrowserWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bIsBackHandler = true;
}

void UNetRoomBrowserWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	JoinButton->OnClicked().AddUObject(this, &ThisClass::JoinSelectedRoom);
	RefreshButton->OnClicked().AddUObject(this, &ThisClass::RefreshRooms);
	BackButton->OnClicked().AddUObject(this, &ThisClass::HandleBackClicked);

	RoomButtonGroup = NewObject<UCommonButtonGroupBase>(this);
	RoomButtonGroup->SetSelectionRequired(false);
	RoomButtonGroup->NativeOnSelectedButtonBaseChanged.AddUObject(this, &ThisClass::HandleRoomSelectionChanged);
}

void UNetRoomBrowserWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	const UGameInstance* OwningGameInstance = GetGameInstance();
	SessionSubsystem = OwningGameInstance ? OwningGameInstance->GetSubsystem<UNetSessionSubsystem>() : nullptr;
	if (!SessionSubsystem)
	{
		return;
	}

	SessionSubsystem->OnNetSession_StateChanged.AddUniqueDynamic(this, &ThisClass::HandleSessionStateChanged);
	SessionSubsystem->OnNetSession_Found.AddUniqueDynamic(this, &ThisClass::HandleSessionsFound);
	SessionSubsystem->OnNetSession_Failed.AddUniqueDynamic(this, &ThisClass::HandleSessionFailed);

	// The screen is reused: drop the results of the previous visit.
	ClearRooms();
	if (SessionSubsystem->GetSessionState() == NetSessionTags::State_Searching)
	{
		// A search started before leaving the screen is still running and will report here.
		StatusText->SetText(LOCTEXT("Searching", "Searching for rooms..."));
		UpdateButtons();
	}
	else
	{
		RefreshRooms();
	}
}

void UNetRoomBrowserWidget::NativeOnDeactivated()
{
	UnbindSessionEvents();

	Super::NativeOnDeactivated();
}

void UNetRoomBrowserWidget::NativeDestruct()
{
	UnbindSessionEvents();

	Super::NativeDestruct();
}

UWidget* UNetRoomBrowserWidget::NativeGetDesiredFocusTarget() const
{
	if (RoomList->GetChildrenCount() > 0)
	{
		return RoomList->GetChildAt(0);
	}
	return BackButton;
}

void UNetRoomBrowserWidget::RefreshRooms()
{
	if (!SessionSubsystem || SessionSubsystem->GetSessionState() != NetSessionTags::State_Idle)
	{
		UpdateButtons();
		return;
	}

	ClearRooms();
	StatusText->SetText(LOCTEXT("Searching", "Searching for rooms..."));
	SessionSubsystem->FindSessions();
}

void UNetRoomBrowserWidget::ClearRooms()
{
	RoomButtonGroup->RemoveAll();
	RoomList->ClearChildren();
	StatusText->SetText(FText::GetEmpty());
	UpdateButtons();
}

void UNetRoomBrowserWidget::JoinSelectedRoom()
{
	const UNetRoomRowWidget* SelectedRoom = GetSelectedRoom();
	if (SessionSubsystem && SelectedRoom && !SelectedRoom->IsRoomFull()
		&& SessionSubsystem->GetSessionState() == NetSessionTags::State_Idle)
	{
		StatusText->SetText(LOCTEXT("Joining", "Joining the room..."));
		SessionSubsystem->JoinSession(SelectedRoom->GetSessionResultId());
	}
}

void UNetRoomBrowserWidget::UpdateButtons()
{
	const bool bCanRequest = SessionSubsystem && SessionSubsystem->GetSessionState() == NetSessionTags::State_Idle;
	const UNetRoomRowWidget* SelectedRoom = GetSelectedRoom();

	JoinButton->SetIsEnabled(bCanRequest && SelectedRoom && !SelectedRoom->IsRoomFull());
	RefreshButton->SetIsEnabled(bCanRequest);
	RoomList->SetIsEnabled(bCanRequest);
}

void UNetRoomBrowserWidget::UnbindSessionEvents()
{
	if (SessionSubsystem)
	{
		SessionSubsystem->OnNetSession_StateChanged.RemoveDynamic(this, &ThisClass::HandleSessionStateChanged);
		SessionSubsystem->OnNetSession_Found.RemoveDynamic(this, &ThisClass::HandleSessionsFound);
		SessionSubsystem->OnNetSession_Failed.RemoveDynamic(this, &ThisClass::HandleSessionFailed);
	}
}

UNetRoomRowWidget* UNetRoomBrowserWidget::GetSelectedRoom() const
{
	return RoomButtonGroup ? Cast<UNetRoomRowWidget>(RoomButtonGroup->GetSelectedButtonBase()) : nullptr;
}

void UNetRoomBrowserWidget::HandleBackClicked()
{
	DeactivateWidget();
}

void UNetRoomBrowserWidget::HandleRoomSelectionChanged(UCommonButtonBase* SelectedButton, int32 SelectedIndex)
{
	UpdateButtons();
}

void UNetRoomBrowserWidget::HandleRoomDoubleClicked()
{
	// The first click of the pair has already selected the row.
	JoinSelectedRoom();
}

void UNetRoomBrowserWidget::HandleSessionStateChanged(FGameplayTag OldState, FGameplayTag NewState)
{
	UpdateButtons();
}

void UNetRoomBrowserWidget::HandleSessionsFound(const TArray<FNetSessionInfo>& Sessions)
{
	ClearRooms();
	if (Sessions.IsEmpty())
	{
		StatusText->SetText(LOCTEXT("NoRooms", "No rooms found."));
	}

	if (!ensureMsgf(RoomRowClass, TEXT("RoomRowClass is not set on %s"), *GetClass()->GetName()))
	{
		return;
	}

	for (const FNetSessionInfo& SessionInfo : Sessions)
	{
		UNetRoomRowWidget* RoomRow = CreateWidget<UNetRoomRowWidget>(GetOwningPlayer(), RoomRowClass);
		RoomList->AddChild(RoomRow);
		RoomRow->SetSessionInfo(SessionInfo);
		RoomRow->OnDoubleClicked().AddUObject(this, &ThisClass::HandleRoomDoubleClicked);
		RoomButtonGroup->AddWidget(RoomRow);
	}

	UpdateButtons();
	RequestRefreshFocus();
}

void UNetRoomBrowserWidget::HandleSessionFailed(FGameplayTag Operation, FGameplayTag Error, const FString& BackendDetail)
{
	StatusText->SetText(NetSessionUIText::GetFailureText(Error));
}

#undef LOCTEXT_NAMESPACE
