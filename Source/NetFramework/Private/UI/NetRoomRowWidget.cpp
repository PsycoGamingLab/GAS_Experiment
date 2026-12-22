#include "UI/NetRoomRowWidget.h"

#include "CommonTextBlock.h"

#define LOCTEXT_NAMESPACE "NetRoomRow"

void UNetRoomRowWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	SetIsSelectable(true);
	// Gamepad and keyboard navigation select the row they move onto.
	SetShouldSelectUponReceivingFocus(true);
}

void UNetRoomRowWidget::SetSessionInfo(const FNetSessionInfo& SessionInfo)
{
	SessionResultId = SessionInfo.ResultId;
	bIsRoomFull = SessionInfo.CurrentPlayers >= SessionInfo.MaxPlayers;

	RoomNameText->SetText(FText::FromString(SessionInfo.HostName));
	PlayersText->SetText(FText::Format(LOCTEXT("Players", "{0}/{1}"), SessionInfo.CurrentPlayers, SessionInfo.MaxPlayers));
	PingText->SetText(FText::Format(LOCTEXT("Ping", "{0} ms"), SessionInfo.PingInMilliseconds));
}

#undef LOCTEXT_NAMESPACE
