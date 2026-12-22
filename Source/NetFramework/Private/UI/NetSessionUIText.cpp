#include "UI/NetSessionUIText.h"

#include "NetSessionTags.h"

#define LOCTEXT_NAMESPACE "NetSessionUIText"

FText NetSessionUIText::GetFailureText(FGameplayTag Error)
{
	if (Error == NetSessionTags::Error_SessionFull)
	{
		return LOCTEXT("RoomFull", "The room is full.");
	}
	if (Error == NetSessionTags::Error_SessionNotFound)
	{
		return LOCTEXT("RoomGone", "The room no longer exists.");
	}
	if (Error == NetSessionTags::Error_LoginFailed)
	{
		return LOCTEXT("LoginFailed", "Online sign-in failed.");
	}
	if (Error == NetSessionTags::Error_ConnectionLost)
	{
		return LOCTEXT("ConnectionLost", "Connection lost.");
	}
	return LOCTEXT("GenericFailure", "Something went wrong. Try again.");
}

#undef LOCTEXT_NAMESPACE
