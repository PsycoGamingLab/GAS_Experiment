#pragma once

#include "NativeGameplayTags.h"

namespace NetMatchTags
{
	// Waiting for every player to arrive
	NETFRAMEWORK_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Phase_Waiting);
	// Everyone is here, still behind the loading screen: pawns and cameras settle
	NETFRAMEWORK_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Phase_Preparing);
	// The map is visible: input opens when it ends
	NETFRAMEWORK_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Phase_Countdown);
	NETFRAMEWORK_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Phase_Playing);
	// The result is on screen
	NETFRAMEWORK_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Phase_Ended);
}
