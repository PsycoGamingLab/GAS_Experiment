#pragma once

#include "CoreMinimal.h"
#include "NetSessionTypes.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NetSessionSubsystem.generated.h"

class FOnlineSessionSearch;
class FUniqueNetId;
class UNetDriver;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNetSessionSimpleEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FNetSessionStateChangedEvent, FGameplayTag, OldState, FGameplayTag, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNetSessionFoundEvent, const TArray<FNetSessionInfo>&, Sessions);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FNetSessionFailedEvent, FGameplayTag, Operation, FGameplayTag, Error, const FString&, BackendDetail);

/**
 * C-01: login, host, find, join, leave, travel and failure handling.
 * Every request ends with an event. A request made in the wrong state fails and changes nothing.
 */
UCLASS()
class NETSESSION_API UNetSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UNetSessionSubsystem();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "NetSession|Session")
	void RequestLogin();

	UFUNCTION(BlueprintCallable, Category = "NetSession|Session")
	void HostSession(const FNetHostSessionParams& HostParams);

	UFUNCTION(BlueprintCallable, Category = "NetSession|Session")
	void FindSessions();

	UFUNCTION(BlueprintCallable, Category = "NetSession|Session")
	void JoinSession(int32 ResultId);

	/** Joins an open room of the same mode, or hosts a new one with these parameters when there is none. */
	UFUNCTION(BlueprintCallable, Category = "NetSession|Session")
	void QuickMatch(const FNetHostSessionParams& RoomParams);

	/** True from the quick match request until a room is joined or created, or the request fails. */
	UFUNCTION(BlueprintPure, Category = "NetSession|Session")
	bool IsQuickMatchActive() const { return bQuickMatchActive; }

	UFUNCTION(BlueprintCallable, Category = "NetSession|Session")
	void LeaveSession();

	/** Host only. */
	UFUNCTION(BlueprintCallable, Category = "NetSession|Session")
	void SetJoinable(bool bJoinable);

	UFUNCTION(BlueprintPure, Category = "NetSession|Session")
	bool IsInitialized() const { return bIsInitialized; }

	UFUNCTION(BlueprintPure, Category = "NetSession|Session")
	FGameplayTag GetSessionState() const { return SessionState; }

	/** EV-09: fires once, after the first successful login. Check IsInitialized before binding. */
	UPROPERTY(BlueprintAssignable, Category = "NetSession|Events")
	FNetSessionSimpleEvent OnNetSession_Initialized;

	/** EV-10 */
	UPROPERTY(BlueprintAssignable, Category = "NetSession|Events")
	FNetSessionStateChangedEvent OnNetSession_StateChanged;

	/** EV-07 */
	UPROPERTY(BlueprintAssignable, Category = "NetSession|Events")
	FNetSessionSimpleEvent OnNetSession_Created;

	/** EV-07 */
	UPROPERTY(BlueprintAssignable, Category = "NetSession|Events")
	FNetSessionFoundEvent OnNetSession_Found;

	/** EV-07 */
	UPROPERTY(BlueprintAssignable, Category = "NetSession|Events")
	FNetSessionSimpleEvent OnNetSession_Joined;

	/** EV-07 */
	UPROPERTY(BlueprintAssignable, Category = "NetSession|Events")
	FNetSessionFailedEvent OnNetSession_Failed;

	/** EV-11 */
	UPROPERTY(BlueprintAssignable, Category = "NetSession|Events")
	FNetSessionSimpleEvent OnNetSession_Destroyed;

private:
	void SetSessionState(FGameplayTag NewState);
	void ReportFailure(FGameplayTag Operation, FGameplayTag Error, const FString& BackendDetail);
	bool CanStartFromIdle(FGameplayTag Operation);

	void ContinueQuickMatch();
	void FinishLogin();
	void CreatePendingSession();
	void JoinPendingSession();
	void DestroyCurrentSession();
	// Not named FinishDestroy: that would silently override UObject::FinishDestroy.
	void CompleteSessionDestroy();
	void TravelToMenu();
	void ClearOnlineDelegates();

	void HandleLoginComplete(int32 LocalUserNum, bool bWasSuccessful, const FUniqueNetId& UserId, const FString& ErrorText);
	void HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful);
	void HandleFindSessionsComplete(bool bWasSuccessful);
	void HandleJoinSessionComplete(FName SessionName, FGameplayTag JoinError, const FString& BackendDetail);
	void HandleStaleSessionDestroyedBeforeCreate(FName SessionName, bool bWasSuccessful);
	void HandleStaleSessionDestroyedBeforeJoin(FName SessionName, bool bWasSuccessful);
	void HandleCurrentSessionDestroyed(FName SessionName, bool bWasSuccessful);

	void HandleNetworkFailure(UWorld* FailedWorld, UNetDriver* FailedNetDriver, ENetworkFailure::Type FailureType, const FString& ErrorText);
	void HandleTravelFailure(UWorld* FailedWorld, ETravelFailure::Type FailureType, const FString& ErrorText);
	void EndSessionAfterFailure(FGameplayTag Error, const FString& BackendDetail);

	FGameplayTag SessionState;
	bool bIsInitialized = false;
	bool bIsSessionHost = false;

	bool bQuickMatchActive = false;
	FNetHostSessionParams QuickMatchParams;
	/** Result ids still to try, best first. */
	TArray<int32> QuickMatchCandidates;

	int32 PendingMaxPlayers = 0;
	FString PendingModeId;
	int32 PendingResultId = INDEX_NONE;
	TSharedPtr<FOnlineSessionSearch> SessionSearch;

	FDelegateHandle LoginCompleteHandle;
	FDelegateHandle CreateCompleteHandle;
	FDelegateHandle FindCompleteHandle;
	FDelegateHandle JoinCompleteHandle;
	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
};
