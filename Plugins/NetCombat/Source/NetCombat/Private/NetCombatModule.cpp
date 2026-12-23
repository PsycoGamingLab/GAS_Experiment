#include "Modules/ModuleManager.h"
#include "NetCombatTypes.h"

DEFINE_LOG_CATEGORY(LogNetCombat);

namespace NetCombatTags
{
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Fire, "Net.Combat.Cooldown.Fire");
	UE_DEFINE_GAMEPLAY_TAG(State_CannotFire, "Net.Combat.State.CannotFire");
	UE_DEFINE_GAMEPLAY_TAG(Data_Damage, "Net.Combat.Data.Damage");
	UE_DEFINE_GAMEPLAY_TAG(Data_CooldownDuration, "Net.Combat.Data.CooldownDuration");
}

IMPLEMENT_MODULE(FDefaultModuleImpl, NetCombat);
