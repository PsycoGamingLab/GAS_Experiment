#include "NetSessionTags.h"

namespace NetSessionTags
{
	UE_DEFINE_GAMEPLAY_TAG(State_LoggedOut, "Net.Session.State.LoggedOut");
	UE_DEFINE_GAMEPLAY_TAG(State_LoggingIn, "Net.Session.State.LoggingIn");
	UE_DEFINE_GAMEPLAY_TAG(State_Idle, "Net.Session.State.Idle");
	UE_DEFINE_GAMEPLAY_TAG(State_Creating, "Net.Session.State.Creating");
	UE_DEFINE_GAMEPLAY_TAG(State_Searching, "Net.Session.State.Searching");
	UE_DEFINE_GAMEPLAY_TAG(State_Joining, "Net.Session.State.Joining");
	UE_DEFINE_GAMEPLAY_TAG(State_InSession, "Net.Session.State.InSession");
	UE_DEFINE_GAMEPLAY_TAG(State_Destroying, "Net.Session.State.Destroying");
	UE_DEFINE_GAMEPLAY_TAG(Operation_Login, "Net.Session.Operation.Login");
	UE_DEFINE_GAMEPLAY_TAG(Operation_Host, "Net.Session.Operation.Host");
	UE_DEFINE_GAMEPLAY_TAG(Operation_Find, "Net.Session.Operation.Find");
	UE_DEFINE_GAMEPLAY_TAG(Operation_Join, "Net.Session.Operation.Join");
	UE_DEFINE_GAMEPLAY_TAG(Operation_Leave, "Net.Session.Operation.Leave");
	UE_DEFINE_GAMEPLAY_TAG(Operation_SetJoinable, "Net.Session.Operation.SetJoinable");
	UE_DEFINE_GAMEPLAY_TAG(Operation_Connection, "Net.Session.Operation.Connection");
	UE_DEFINE_GAMEPLAY_TAG(Operation_QuickMatch, "Net.Session.Operation.QuickMatch");
	UE_DEFINE_GAMEPLAY_TAG(Error_Busy, "Net.Session.Error.Busy");
	UE_DEFINE_GAMEPLAY_TAG(Error_NotLoggedIn, "Net.Session.Error.NotLoggedIn");
	UE_DEFINE_GAMEPLAY_TAG(Error_LoginFailed, "Net.Session.Error.LoginFailed");
	UE_DEFINE_GAMEPLAY_TAG(Error_CreateFailed, "Net.Session.Error.CreateFailed");
	UE_DEFINE_GAMEPLAY_TAG(Error_SearchFailed, "Net.Session.Error.SearchFailed");
	UE_DEFINE_GAMEPLAY_TAG(Error_JoinFailed, "Net.Session.Error.JoinFailed");
	UE_DEFINE_GAMEPLAY_TAG(Error_SessionFull, "Net.Session.Error.SessionFull");
	UE_DEFINE_GAMEPLAY_TAG(Error_SessionNotFound, "Net.Session.Error.SessionNotFound");
	UE_DEFINE_GAMEPLAY_TAG(Error_AlreadyInSession, "Net.Session.Error.AlreadyInSession");
	UE_DEFINE_GAMEPLAY_TAG(Error_ConnectionLost, "Net.Session.Error.ConnectionLost");
	UE_DEFINE_GAMEPLAY_TAG(Error_TravelFailed, "Net.Session.Error.TravelFailed");
}
