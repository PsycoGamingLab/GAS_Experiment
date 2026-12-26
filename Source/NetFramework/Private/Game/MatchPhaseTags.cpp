#include "Game/MatchPhaseTags.h"

namespace NetMatchTags
{
	UE_DEFINE_GAMEPLAY_TAG(Phase_Waiting, "Net.Match.Phase.Waiting");
	UE_DEFINE_GAMEPLAY_TAG(Phase_Preparing, "Net.Match.Phase.Preparing");
	UE_DEFINE_GAMEPLAY_TAG(Phase_Countdown, "Net.Match.Phase.Countdown");
	UE_DEFINE_GAMEPLAY_TAG(Phase_Playing, "Net.Match.Phase.Playing");
	UE_DEFINE_GAMEPLAY_TAG(Phase_Ended, "Net.Match.Phase.Ended");
}
