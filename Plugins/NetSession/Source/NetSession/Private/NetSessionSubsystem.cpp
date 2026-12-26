#include "NetSessionSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"
#include "NetBackendTraits.h"
#include "NetSessionLog.h"
#include "NetSessionSettings.h"
#include "NetSessionTags.h"
#include "GameFramework/PlayerController.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"

namespace
{
	constexpr int32 PrimaryLocalUser = 0;
	const FName ProjectSearchSettingName(TEXT("NETPROJECTKEY"));
	const FName ModeSettingName(TEXT("NETMODEID"));

	IOnlineSubsystem* GetOnlineBackend(const UGameInstance* OwningGameInstance)
	{
		// World aware, so that each PIE instance gets its own backend instance.
		return Online::GetSubsystem(OwningGameInstance->GetWorld());
	}

	IOnlineSessionPtr GetSessionInterface(const UGameInstance* OwningGameInstance)
	{
		const IOnlineSubsystem* OnlineBackend = GetOnlineBackend(OwningGameInstance);
		return OnlineBackend ? OnlineBackend->GetSessionInterface() : nullptr;
	}

	FNetBackendTraits GetBackendTraits(const UGameInstance* OwningGameInstance)
	{
		const IOnlineSubsystem* OnlineBackend = GetOnlineBackend(OwningGameInstance);
		return FNetBackendTraits::FromSubsystemName(OnlineBackend ? OnlineBackend->GetSubsystemName() : NAME_None);
	}

	/** An empty tag means the join succeeded. */
	FGameplayTag GetJoinError(const EOnJoinSessionCompleteResult::Type JoinResult)
	{
		switch (JoinResult)
		{
		case EOnJoinSessionCompleteResult::Success:
			return FGameplayTag();
		case EOnJoinSessionCompleteResult::SessionIsFull:
			return NetSessionTags::Error_SessionFull;
		case EOnJoinSessionCompleteResult::SessionDoesNotExist:
			return NetSessionTags::Error_SessionNotFound;
		case EOnJoinSessionCompleteResult::AlreadyInSession:
			return NetSessionTags::Error_AlreadyInSession;
		default:
			return NetSessionTags::Error_JoinFailed;
		}
	}
}

UNetSessionSubsystem::UNetSessionSubsystem()
	: SessionState(NetSessionTags::State_LoggedOut)
{
}

void UNetSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &ThisClass::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ThisClass::HandleTravelFailure);
	}
}

void UNetSessionSubsystem::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}

	ClearOnlineDelegates();

	const IOnlineSessionPtr Sessions = GetSessionInterface(GetGameInstance());
	if (Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}

	Super::Deinitialize();
}

void UNetSessionSubsystem::RequestLogin()
{
	if (SessionState != NetSessionTags::State_LoggedOut)
	{
		ReportFailure(NetSessionTags::Operation_Login, NetSessionTags::Error_Busy, TEXT("Already logged in or logging in"));
		return;
	}

	const IOnlineSubsystem* OnlineBackend = GetOnlineBackend(GetGameInstance());
	const IOnlineIdentityPtr Identity = OnlineBackend ? OnlineBackend->GetIdentityInterface() : nullptr;
	if (!Identity.IsValid())
	{
		ReportFailure(NetSessionTags::Operation_Login, NetSessionTags::Error_LoginFailed, TEXT("No online identity interface"));
		return;
	}

	SetSessionState(NetSessionTags::State_LoggingIn);

	const FNetBackendTraits Traits = GetBackendTraits(GetGameInstance());
	if (Identity->GetLoginStatus(PrimaryLocalUser) == ELoginStatus::LoggedIn)
	{
		FinishLogin();
		return;
	}
	if (!Traits.bNeedsExplicitLogin)
	{
		SetSessionState(NetSessionTags::State_LoggedOut);
		ReportFailure(NetSessionTags::Operation_Login, NetSessionTags::Error_LoginFailed, TEXT("The store client is not logged in"));
		return;
	}

	LoginCompleteHandle = Identity->AddOnLoginCompleteDelegate_Handle(PrimaryLocalUser,
		FOnLoginCompleteDelegate::CreateUObject(this, &ThisClass::HandleLoginComplete));
	const FDelegateHandle RequestHandle = LoginCompleteHandle;

	// PIE and the Dev Auth Tool pass credentials on the command line, which AutoLogin reads.
	FString CommandLineAuthType;
	const bool bHasCommandLineCredentials = FParse::Value(FCommandLine::Get(), TEXT("AUTH_TYPE="), CommandLineAuthType);

	bool bStarted = false;
	if (Traits.bUsesAccountPortal && !bHasCommandLineCredentials && !GIsEditor)
	{
		FOnlineAccountCredentials PortalCredentials;
		PortalCredentials.Type = TEXT("accountportal");
		bStarted = Identity->Login(PrimaryLocalUser, PortalCredentials);
	}
	else
	{
		bStarted = Identity->AutoLogin(PrimaryLocalUser);
	}

	// The callback may already have run synchronously, in which case it reset the handle.
	if (!bStarted && LoginCompleteHandle.IsValid() && LoginCompleteHandle == RequestHandle)
	{
		Identity->ClearOnLoginCompleteDelegate_Handle(PrimaryLocalUser, LoginCompleteHandle);
		SetSessionState(NetSessionTags::State_LoggedOut);
		ReportFailure(NetSessionTags::Operation_Login, NetSessionTags::Error_LoginFailed, TEXT("Login request refused"));
	}
}

void UNetSessionSubsystem::HandleLoginComplete(int32 LocalUserNum, bool bWasSuccessful, const FUniqueNetId& UserId, const FString& ErrorText)
{
	const IOnlineSubsystem* OnlineBackend = GetOnlineBackend(GetGameInstance());
	const IOnlineIdentityPtr Identity = OnlineBackend ? OnlineBackend->GetIdentityInterface() : nullptr;
	if (Identity.IsValid())
	{
		Identity->ClearOnLoginCompleteDelegate_Handle(LocalUserNum, LoginCompleteHandle);
	}
	LoginCompleteHandle.Reset();

	if (SessionState != NetSessionTags::State_LoggingIn)
	{
		return;
	}

	if (bWasSuccessful)
	{
		FinishLogin();
		return;
	}

	SetSessionState(NetSessionTags::State_LoggedOut);
	ReportFailure(NetSessionTags::Operation_Login, NetSessionTags::Error_LoginFailed, ErrorText);
}

void UNetSessionSubsystem::FinishLogin()
{
	SetSessionState(NetSessionTags::State_Idle);
	if (!bIsInitialized)
	{
		bIsInitialized = true;
		OnNetSession_Initialized.Broadcast();
	}
}

void UNetSessionSubsystem::HostSession(const FNetHostSessionParams& HostParams)
{
	if (!CanStartFromIdle(NetSessionTags::Operation_Host))
	{
		return;
	}

	const UNetSessionSettings* Settings = GetDefault<UNetSessionSettings>();
	if (Settings->LobbyMap.IsNull())
	{
		ReportFailure(NetSessionTags::Operation_Host, NetSessionTags::Error_CreateFailed, TEXT("LobbyMap is not set in the NetSession settings"));
		return;
	}

	const IOnlineSessionPtr Sessions = GetSessionInterface(GetGameInstance());
	if (!Sessions.IsValid())
	{
		ReportFailure(NetSessionTags::Operation_Host, NetSessionTags::Error_CreateFailed, TEXT("No online session interface"));
		return;
	}

	PendingMaxPlayers = HostParams.MaxPlayers > 0 ? HostParams.MaxPlayers : Settings->MaxPlayers;
	PendingModeId = HostParams.ModeId;
	SetSessionState(NetSessionTags::State_Creating);

	if (Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession,
			FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleStaleSessionDestroyedBeforeCreate));
		return;
	}

	CreatePendingSession();
}

void UNetSessionSubsystem::HandleStaleSessionDestroyedBeforeCreate(FName SessionName, bool bWasSuccessful)
{
	if (SessionState != NetSessionTags::State_Creating)
	{
		return;
	}

	if (!bWasSuccessful)
	{
		SetSessionState(NetSessionTags::State_Idle);
		ReportFailure(NetSessionTags::Operation_Host, NetSessionTags::Error_CreateFailed, TEXT("Could not destroy the previous session"));
		return;
	}

	CreatePendingSession();
}

void UNetSessionSubsystem::CreatePendingSession()
{
	const IOnlineSessionPtr Sessions = GetSessionInterface(GetGameInstance());
	if (!Sessions.IsValid())
	{
		SetSessionState(NetSessionTags::State_Idle);
		ReportFailure(NetSessionTags::Operation_Host, NetSessionTags::Error_CreateFailed, TEXT("No online session interface"));
		return;
	}

	const FNetBackendTraits Traits = GetBackendTraits(GetGameInstance());

	FOnlineSessionSettings SessionSettings;
	SessionSettings.NumPublicConnections = PendingMaxPlayers;
	SessionSettings.bIsLANMatch = Traits.bIsLanMatch;
	SessionSettings.bShouldAdvertise = true;
	SessionSettings.bAllowJoinInProgress = true;
	SessionSettings.bAllowInvites = true;
	SessionSettings.bUsesPresence = Traits.bUsesLobbies;
	SessionSettings.bUseLobbiesIfAvailable = Traits.bUsesLobbies;
	SessionSettings.bAllowJoinViaPresence = Traits.bUsesLobbies;
	SessionSettings.Set(ProjectSearchSettingName, GetDefault<UNetSessionSettings>()->ProjectSearchKey,
		EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	if (!PendingModeId.IsEmpty())
	{
		SessionSettings.Set(ModeSettingName, PendingModeId, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	}

	CreateCompleteHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleCreateSessionComplete));
	const FDelegateHandle RequestHandle = CreateCompleteHandle;

	const bool bStarted = Sessions->CreateSession(PrimaryLocalUser, NAME_GameSession, SessionSettings);
	if (!bStarted && CreateCompleteHandle.IsValid() && CreateCompleteHandle == RequestHandle)
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateCompleteHandle);
		SetSessionState(NetSessionTags::State_Idle);
		ReportFailure(NetSessionTags::Operation_Host, NetSessionTags::Error_CreateFailed, TEXT("Create request refused"));
	}
}

void UNetSessionSubsystem::HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
	const IOnlineSessionPtr Sessions = GetSessionInterface(GetGameInstance());
	if (Sessions.IsValid())
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateCompleteHandle);
	}
	CreateCompleteHandle.Reset();

	if (SessionState != NetSessionTags::State_Creating)
	{
		return;
	}

	if (!bWasSuccessful)
	{
		SetSessionState(NetSessionTags::State_Idle);
		ReportFailure(NetSessionTags::Operation_Host, NetSessionTags::Error_CreateFailed, TEXT("The backend did not create the session"));
		return;
	}

	bIsSessionHost = true;
	SetSessionState(NetSessionTags::State_InSession);
	OnNetSession_Created.Broadcast();

	// A hard travel with the listen option works both from a standalone menu and with seamless travel game modes.
	const FString LobbyPackageName = GetDefault<UNetSessionSettings>()->LobbyMap.GetLongPackageName();
	UGameplayStatics::OpenLevel(GetGameInstance(), FName(*LobbyPackageName), true, TEXT("listen"));
}

void UNetSessionSubsystem::FindSessions()
{
	if (!CanStartFromIdle(NetSessionTags::Operation_Find))
	{
		return;
	}

	const IOnlineSessionPtr Sessions = GetSessionInterface(GetGameInstance());
	if (!Sessions.IsValid())
	{
		ReportFailure(NetSessionTags::Operation_Find, NetSessionTags::Error_SearchFailed, TEXT("No online session interface"));
		return;
	}

	const UNetSessionSettings* Settings = GetDefault<UNetSessionSettings>();
	const FNetBackendTraits Traits = GetBackendTraits(GetGameInstance());

	SessionSearch = MakeShared<FOnlineSessionSearch>();
	SessionSearch->MaxSearchResults = Settings->MaxSearchResults;
	SessionSearch->bIsLanQuery = Traits.bIsLanMatch;
	if (Traits.bUsesLobbies)
	{
		SessionSearch->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
		SessionSearch->QuerySettings.Set(ProjectSearchSettingName, Settings->ProjectSearchKey, EOnlineComparisonOp::Equals);
		if (bQuickMatchActive && !QuickMatchParams.ModeId.IsEmpty())
		{
			// Rooms of other modes must not use up the result limit
			SessionSearch->QuerySettings.Set(ModeSettingName, QuickMatchParams.ModeId, EOnlineComparisonOp::Equals);
		}
	}

	SetSessionState(NetSessionTags::State_Searching);
	FindCompleteHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &ThisClass::HandleFindSessionsComplete));
	const FDelegateHandle RequestHandle = FindCompleteHandle;

	const bool bStarted = Sessions->FindSessions(PrimaryLocalUser, SessionSearch.ToSharedRef());
	if (!bStarted && FindCompleteHandle.IsValid() && FindCompleteHandle == RequestHandle)
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindCompleteHandle);
		SetSessionState(NetSessionTags::State_Idle);
		ReportFailure(NetSessionTags::Operation_Find, NetSessionTags::Error_SearchFailed, TEXT("Search request refused"));
	}
}

void UNetSessionSubsystem::HandleFindSessionsComplete(bool bWasSuccessful)
{
	const IOnlineSessionPtr Sessions = GetSessionInterface(GetGameInstance());
	if (Sessions.IsValid())
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindCompleteHandle);
	}
	FindCompleteHandle.Reset();

	if (SessionState != NetSessionTags::State_Searching)
	{
		return;
	}

	SetSessionState(NetSessionTags::State_Idle);
	if (!bWasSuccessful || !SessionSearch.IsValid())
	{
		ReportFailure(NetSessionTags::Operation_Find, NetSessionTags::Error_SearchFailed, TEXT("The backend search failed"));
		return;
	}

	const FString& ProjectSearchKey = GetDefault<UNetSessionSettings>()->ProjectSearchKey;
	TArray<FNetSessionInfo> FoundSessions;
	for (int32 ResultIndex = 0; ResultIndex < SessionSearch->SearchResults.Num(); ++ResultIndex)
	{
		const FOnlineSessionSearchResult& SearchResult = SessionSearch->SearchResults[ResultIndex];

		// Some backends ignore query settings, so filter here too.
		FString ResultProjectKey;
		SearchResult.Session.SessionSettings.Get(ProjectSearchSettingName, ResultProjectKey);
		if (ResultProjectKey != ProjectSearchKey)
		{
			continue;
		}

		FNetSessionInfo& SessionInfo = FoundSessions.AddDefaulted_GetRef();
		SessionInfo.ResultId = ResultIndex;
		SessionInfo.HostName = SearchResult.Session.OwningUserName;
		SessionInfo.MaxPlayers = SearchResult.Session.SessionSettings.NumPublicConnections;
		SessionInfo.CurrentPlayers = SessionInfo.MaxPlayers - SearchResult.Session.NumOpenPublicConnections;
		SessionInfo.PingInMilliseconds = SearchResult.PingInMs;
		SearchResult.Session.SessionSettings.Get(ModeSettingName, SessionInfo.ModeId);
	}

	if (bQuickMatchActive)
	{
		FoundSessions.RemoveAll([this](const FNetSessionInfo& SessionInfo)
		{
			return SessionInfo.ModeId != QuickMatchParams.ModeId || SessionInfo.CurrentPlayers >= SessionInfo.MaxPlayers;
		});
		// The fullest room starts first
		FoundSessions.StableSort([](const FNetSessionInfo& FirstSession, const FNetSessionInfo& SecondSession)
		{
			return FirstSession.CurrentPlayers != SecondSession.CurrentPlayers
				? FirstSession.CurrentPlayers > SecondSession.CurrentPlayers
				: FirstSession.PingInMilliseconds < SecondSession.PingInMilliseconds;
		});
		for (const FNetSessionInfo& SessionInfo : FoundSessions)
		{
			QuickMatchCandidates.Add(SessionInfo.ResultId);
		}
		ContinueQuickMatch();
		return;
	}

	OnNetSession_Found.Broadcast(FoundSessions);
}

void UNetSessionSubsystem::QuickMatch(const FNetHostSessionParams& RoomParams)
{
	if (!CanStartFromIdle(NetSessionTags::Operation_QuickMatch))
	{
		return;
	}

	bQuickMatchActive = true;
	QuickMatchParams = RoomParams;
	QuickMatchCandidates.Reset();
	FindSessions();
}

void UNetSessionSubsystem::ContinueQuickMatch()
{
	if (QuickMatchCandidates.IsEmpty())
	{
		HostSession(QuickMatchParams);
		return;
	}

	const int32 NextResultId = QuickMatchCandidates[0];
	QuickMatchCandidates.RemoveAt(0);
	JoinSession(NextResultId);
}

void UNetSessionSubsystem::JoinSession(int32 ResultId)
{
	if (!CanStartFromIdle(NetSessionTags::Operation_Join))
	{
		return;
	}

	if (!SessionSearch.IsValid() || !SessionSearch->SearchResults.IsValidIndex(ResultId))
	{
		ReportFailure(NetSessionTags::Operation_Join, NetSessionTags::Error_SessionNotFound, TEXT("Unknown result id"));
		return;
	}

	const IOnlineSessionPtr Sessions = GetSessionInterface(GetGameInstance());
	if (!Sessions.IsValid())
	{
		ReportFailure(NetSessionTags::Operation_Join, NetSessionTags::Error_JoinFailed, TEXT("No online session interface"));
		return;
	}

	PendingResultId = ResultId;
	SetSessionState(NetSessionTags::State_Joining);

	if (Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession,
			FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleStaleSessionDestroyedBeforeJoin));
		return;
	}

	JoinPendingSession();
}

void UNetSessionSubsystem::HandleStaleSessionDestroyedBeforeJoin(FName SessionName, bool bWasSuccessful)
{
	if (SessionState != NetSessionTags::State_Joining)
	{
		return;
	}

	if (!bWasSuccessful)
	{
		SetSessionState(NetSessionTags::State_Idle);
		ReportFailure(NetSessionTags::Operation_Join, NetSessionTags::Error_JoinFailed, TEXT("Could not destroy the previous session"));
		return;
	}

	JoinPendingSession();
}

void UNetSessionSubsystem::JoinPendingSession()
{
	const IOnlineSessionPtr Sessions = GetSessionInterface(GetGameInstance());
	if (!Sessions.IsValid() || !SessionSearch.IsValid() || !SessionSearch->SearchResults.IsValidIndex(PendingResultId))
	{
		SetSessionState(NetSessionTags::State_Idle);
		ReportFailure(NetSessionTags::Operation_Join, NetSessionTags::Error_JoinFailed, TEXT("The search result is no longer available"));
		return;
	}

	// Search results do not always carry the lobby flags, and joining requires them.
	const FNetBackendTraits Traits = GetBackendTraits(GetGameInstance());
	FOnlineSessionSearchResult SelectedResult = SessionSearch->SearchResults[PendingResultId];
	SelectedResult.Session.SessionSettings.bUsesPresence = Traits.bUsesLobbies;
	SelectedResult.Session.SessionSettings.bUseLobbiesIfAvailable = Traits.bUsesLobbies;

	JoinCompleteHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateWeakLambda(this,
			[this](FName SessionName, EOnJoinSessionCompleteResult::Type JoinResult)
			{
				HandleJoinSessionComplete(SessionName, GetJoinError(JoinResult), LexToString(JoinResult));
			}));
	const FDelegateHandle RequestHandle = JoinCompleteHandle;

	const bool bStarted = Sessions->JoinSession(PrimaryLocalUser, NAME_GameSession, SelectedResult);
	if (!bStarted && JoinCompleteHandle.IsValid() && JoinCompleteHandle == RequestHandle)
	{
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinCompleteHandle);
		SetSessionState(NetSessionTags::State_Idle);
		ReportFailure(NetSessionTags::Operation_Join, NetSessionTags::Error_JoinFailed, TEXT("Join request refused"));
	}
}

void UNetSessionSubsystem::HandleJoinSessionComplete(FName SessionName, FGameplayTag JoinError, const FString& BackendDetail)
{
	const IOnlineSessionPtr Sessions = GetSessionInterface(GetGameInstance());
	if (Sessions.IsValid())
	{
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinCompleteHandle);
	}
	JoinCompleteHandle.Reset();

	if (SessionState != NetSessionTags::State_Joining)
	{
		return;
	}

	FString ConnectString;
	APlayerController* LocalPlayerOwner = GetGameInstance()->GetFirstLocalPlayerController();
	const bool bJoined = !JoinError.IsValid()
		&& Sessions.IsValid()
		&& Sessions->GetResolvedConnectString(SessionName, ConnectString)
		&& IsValid(LocalPlayerOwner);

	if (!bJoined)
	{
		// A half joined session is destroyed by the next host or join request.
		SetSessionState(NetSessionTags::State_Idle);
		ReportFailure(NetSessionTags::Operation_Join,
			JoinError.IsValid() ? JoinError : NetSessionTags::Error_JoinFailed.GetTag(), BackendDetail);
		return;
	}

	bIsSessionHost = false;
	SetSessionState(NetSessionTags::State_InSession);
	OnNetSession_Joined.Broadcast();
	LocalPlayerOwner->ClientTravel(ConnectString, TRAVEL_Absolute);
}

void UNetSessionSubsystem::LeaveSession()
{
	if (SessionState != NetSessionTags::State_InSession)
	{
		const FGameplayTag Error = SessionState == NetSessionTags::State_LoggedOut
			? NetSessionTags::Error_NotLoggedIn.GetTag() : NetSessionTags::Error_Busy.GetTag();
		ReportFailure(NetSessionTags::Operation_Leave, Error, TEXT("Not in a session"));
		return;
	}

	DestroyCurrentSession();
}

void UNetSessionSubsystem::DestroyCurrentSession()
{
	SetSessionState(NetSessionTags::State_Destroying);

	// The engine may already have removed the session while handling a disconnect.
	const IOnlineSessionPtr Sessions = GetSessionInterface(GetGameInstance());
	if (!Sessions.IsValid() || !Sessions->GetNamedSession(NAME_GameSession))
	{
		CompleteSessionDestroy();
		return;
	}

	Sessions->DestroySession(NAME_GameSession,
		FOnDestroySessionCompleteDelegate::CreateUObject(this, &ThisClass::HandleCurrentSessionDestroyed));
}

void UNetSessionSubsystem::HandleCurrentSessionDestroyed(FName SessionName, bool bWasSuccessful)
{
	if (SessionState != NetSessionTags::State_Destroying)
	{
		return;
	}

	if (!bWasSuccessful)
	{
		UE_LOG(LogNetSession, Warning, TEXT("The backend failed to destroy session %s"), *SessionName.ToString());
	}

	CompleteSessionDestroy();
}

void UNetSessionSubsystem::CompleteSessionDestroy()
{
	bIsSessionHost = false;
	SetSessionState(NetSessionTags::State_Idle);
	OnNetSession_Destroyed.Broadcast();
	TravelToMenu();
}

void UNetSessionSubsystem::TravelToMenu()
{
	const TSoftObjectPtr<UWorld>& MenuMap = GetDefault<UNetSessionSettings>()->MenuMap;
	if (MenuMap.IsNull())
	{
		GetGameInstance()->ReturnToMainMenu();
		return;
	}

	UGameplayStatics::OpenLevel(GetGameInstance(), FName(*MenuMap.GetLongPackageName()));
}

void UNetSessionSubsystem::SetJoinable(bool bJoinable)
{
	const IOnlineSessionPtr Sessions = GetSessionInterface(GetGameInstance());
	const FNamedOnlineSession* NamedSession = Sessions.IsValid() ? Sessions->GetNamedSession(NAME_GameSession) : nullptr;
	if (SessionState != NetSessionTags::State_InSession || !bIsSessionHost || !NamedSession)
	{
		ReportFailure(NetSessionTags::Operation_SetJoinable, NetSessionTags::Error_Busy, TEXT("Only the host of a session can change this"));
		return;
	}

	FOnlineSessionSettings UpdatedSettings = NamedSession->SessionSettings;
	UpdatedSettings.bShouldAdvertise = bJoinable;
	UpdatedSettings.bAllowJoinInProgress = bJoinable;
	UpdatedSettings.bAllowInvites = bJoinable;
	UpdatedSettings.bAllowJoinViaPresence = bJoinable && UpdatedSettings.bUsesPresence;

	if (!Sessions->UpdateSession(NAME_GameSession, UpdatedSettings))
	{
		UE_LOG(LogNetSession, Warning, TEXT("The backend refused the session update"));
	}
}

void UNetSessionSubsystem::HandleNetworkFailure(UWorld* FailedWorld, UNetDriver* FailedNetDriver, ENetworkFailure::Type FailureType, const FString& ErrorText)
{
	// Several PIE game instances can share this process.
	// A server that refuses the connection (for example a full room) fails before any world exists.
	const FWorldContext* OwnContext = GetGameInstance()->GetWorldContext();
	const bool bIsOwnPendingConnection = !FailedWorld && FailedNetDriver && OwnContext && OwnContext->PendingNetGame
		&& OwnContext->PendingNetGame->NetDriver == FailedNetDriver;
	const bool bIsOwnWorld = FailedWorld && FailedWorld->GetGameInstance() == GetGameInstance();
	if (!bIsOwnWorld && !bIsOwnPendingConnection)
	{
		return;
	}

	// On the host, a client dropping also lands here and must not end the session.
	const bool bHostCannotListen = FailureType == ENetworkFailure::NetDriverListenFailure
		|| FailureType == ENetworkFailure::NetDriverCreateFailure;
	if (bIsSessionHost && !bHostCannotListen)
	{
		return;
	}

	EndSessionAfterFailure(NetSessionTags::Error_ConnectionLost, ErrorText);
}

void UNetSessionSubsystem::HandleTravelFailure(UWorld* FailedWorld, ETravelFailure::Type FailureType, const FString& ErrorText)
{
	if (!FailedWorld || FailedWorld->GetGameInstance() != GetGameInstance())
	{
		return;
	}

	EndSessionAfterFailure(NetSessionTags::Error_TravelFailed, ErrorText);
}

void UNetSessionSubsystem::EndSessionAfterFailure(FGameplayTag Error, const FString& BackendDetail)
{
	if (SessionState != NetSessionTags::State_InSession)
	{
		return;
	}

	ReportFailure(NetSessionTags::Operation_Connection, Error, BackendDetail);

	// A listener of the failure event may already have left the session.
	if (SessionState == NetSessionTags::State_InSession)
	{
		DestroyCurrentSession();
	}
}

bool UNetSessionSubsystem::CanStartFromIdle(FGameplayTag Operation)
{
	if (SessionState == NetSessionTags::State_Idle)
	{
		return true;
	}

	FGameplayTag Error = NetSessionTags::Error_Busy;
	if (SessionState == NetSessionTags::State_LoggedOut)
	{
		Error = NetSessionTags::Error_NotLoggedIn;
	}
	else if (SessionState == NetSessionTags::State_InSession)
	{
		Error = NetSessionTags::Error_AlreadyInSession;
	}

	ReportFailure(Operation, Error, SessionState.ToString());
	return false;
}

void UNetSessionSubsystem::SetSessionState(FGameplayTag NewState)
{
	if (SessionState == NewState)
	{
		return;
	}

	const FGameplayTag OldState = SessionState;
	SessionState = NewState;
	if (NewState == NetSessionTags::State_InSession)
	{
		bQuickMatchActive = false;
	}
	OnNetSession_StateChanged.Broadcast(OldState, NewState);
}

void UNetSessionSubsystem::ReportFailure(FGameplayTag Operation, FGameplayTag Error, const FString& BackendDetail)
{
	UE_LOG(LogNetSession, Warning, TEXT("%s failed with %s: %s"), *Operation.ToString(), *Error.ToString(), *BackendDetail);

	// A state other than idle means that a request was refused while quick match is still working
	if (bQuickMatchActive && SessionState == NetSessionTags::State_Idle)
	{
		if (Operation == NetSessionTags::Operation_Join)
		{
			// The room filled up or closed in the meantime: try the next one
			ContinueQuickMatch();
			return;
		}
		bQuickMatchActive = false;
	}

	OnNetSession_Failed.Broadcast(Operation, Error, BackendDetail);
}

void UNetSessionSubsystem::ClearOnlineDelegates()
{
	const IOnlineSubsystem* OnlineBackend = GetOnlineBackend(GetGameInstance());
	if (!OnlineBackend)
	{
		return;
	}

	if (const IOnlineIdentityPtr Identity = OnlineBackend->GetIdentityInterface())
	{
		Identity->ClearOnLoginCompleteDelegate_Handle(PrimaryLocalUser, LoginCompleteHandle);
	}

	if (const IOnlineSessionPtr Sessions = OnlineBackend->GetSessionInterface())
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateCompleteHandle);
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindCompleteHandle);
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinCompleteHandle);
	}
}
