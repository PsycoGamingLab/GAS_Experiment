#include "UI/NetMainMenuWidget.h"

#include "CommonButtonBase.h"
#include "CommonTextBlock.h"
#include "Engine/GameInstance.h"
#include "Input/CommonUIInputTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "NetSessionSubsystem.h"
#include "NetSessionTags.h"
#include "UI/NetPlayModeWidget.h"
#include "UI/NetRoomBrowserWidget.h"
#include "UI/NetSessionUIText.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

#define LOCTEXT_NAMESPACE "NetMainMenu"

TOptional<FUIInputConfig> UNetMainMenuWidget::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
}

void UNetMainMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	CreateButton->OnClicked().AddUObject(this, &ThisClass::HandleCreateClicked);
	FindRoomsButton->OnClicked().AddUObject(this, &ThisClass::HandleFindRoomsClicked);
	QuickPlayButton->OnClicked().AddUObject(this, &ThisClass::HandleQuickPlayClicked);
	QuitButton->OnClicked().AddUObject(this, &ThisClass::HandleQuitClicked);

	ScreenStack->OnDisplayedWidgetChanged().AddUObject(this, &ThisClass::HandleDisplayedScreenChanged);

	// Options are not available yet.
	OptionsButton->SetIsEnabled(false);
}

void UNetMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	const UGameInstance* OwningGameInstance = GetGameInstance();
	SessionSubsystem = OwningGameInstance ? OwningGameInstance->GetSubsystem<UNetSessionSubsystem>() : nullptr;
	if (!SessionSubsystem)
	{
		return;
	}

	SessionSubsystem->OnNetSession_StateChanged.AddUniqueDynamic(this, &ThisClass::HandleSessionStateChanged);
	SessionSubsystem->OnNetSession_Failed.AddUniqueDynamic(this, &ThisClass::HandleSessionFailed);

	StatusText->SetText(FText::GetEmpty());
	RefreshFromSessionState();

	if (SessionSubsystem->GetSessionState() == NetSessionTags::State_LoggedOut)
	{
		SessionSubsystem->RequestLogin();
	}
}

void UNetMainMenuWidget::NativeDestruct()
{
	if (SessionSubsystem)
	{
		SessionSubsystem->OnNetSession_StateChanged.RemoveDynamic(this, &ThisClass::HandleSessionStateChanged);
		SessionSubsystem->OnNetSession_Failed.RemoveDynamic(this, &ThisClass::HandleSessionFailed);
	}

	Super::NativeDestruct();
}

UWidget* UNetMainMenuWidget::NativeGetDesiredFocusTarget() const
{
	return CreateButton;
}

void UNetMainMenuWidget::HandleCreateClicked()
{
	if (SessionSubsystem)
	{
		StatusText->SetText(LOCTEXT("Creating", "Creating the room..."));
		SessionSubsystem->HostSession(FNetHostSessionParams());
	}
}

void UNetMainMenuWidget::HandleFindRoomsClicked()
{
	if (ensureMsgf(RoomBrowserClass, TEXT("RoomBrowserClass is not set on %s"), *GetClass()->GetName()))
	{
		StatusText->SetText(FText::GetEmpty());
		ScreenStack->AddWidget<UNetRoomBrowserWidget>(RoomBrowserClass);
	}
}

void UNetMainMenuWidget::HandleQuickPlayClicked()
{
	if (ensureMsgf(PlayModeClass, TEXT("PlayModeClass is not set on %s"), *GetClass()->GetName()))
	{
		StatusText->SetText(FText::GetEmpty());
		ScreenStack->AddWidget<UNetPlayModeWidget>(PlayModeClass);
	}
}

void UNetMainMenuWidget::HandleQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UNetMainMenuWidget::HandleDisplayedScreenChanged(UCommonActivatableWidget* DisplayedScreen)
{
	MenuPanel->SetVisibility(DisplayedScreen ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
}

void UNetMainMenuWidget::RefreshFromSessionState()
{
	// Quick match passes through idle between its steps
	const bool bCanRequest = SessionSubsystem && SessionSubsystem->GetSessionState() == NetSessionTags::State_Idle
		&& !SessionSubsystem->IsQuickMatchActive();
	CreateButton->SetIsEnabled(bCanRequest);
	QuickPlayButton->SetIsEnabled(bCanRequest);
	FindRoomsButton->SetIsEnabled(bCanRequest);
}

void UNetMainMenuWidget::HandleSessionStateChanged(FGameplayTag OldState, FGameplayTag NewState)
{
	RefreshFromSessionState();
}

void UNetMainMenuWidget::HandleSessionFailed(FGameplayTag Operation, FGameplayTag Error, const FString& BackendDetail)
{
	// Quick match is already over here, while the last state change came before that
	RefreshFromSessionState();
	StatusText->SetText(NetSessionUIText::GetFailureText(Error));
}

#undef LOCTEXT_NAMESPACE
