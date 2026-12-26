// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "NetworkingGameState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLobbyPlayerListChanged);


/**
 * 
 */
UCLASS()
class NETFRAMEWORK_API ANetworkingGameState : public AGameState
{
	GENERATED_BODY()
	
	public:
	
	UPROPERTY(Replicated)
	float CountdownEndTime;
	
	UPROPERTY(BlueprintAssignable)
	FOnLobbyPlayerListChanged OnPlayerListChanged;
	
	//Verify if all players are ready
	UFUNCTION(BlueprintCallable)
	bool CheckAllPlayerReady();
	
	UFUNCTION(BlueprintCallable)
	void StartCountdown(float Duration);
	
	UFUNCTION(BlueprintCallable)
	void CancelCountdown();
	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Countdown")
	float GetRemainingCountdownTime() const;
	
	UFUNCTION()
	void OnCountdownFinished();
	
	UFUNCTION()
	void OnPlayerReadyChanged();
	
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Countdown")
	bool IsCountdownActive() const { return bCountdownActive;}
	
	UPROPERTY(EditAnywhere)
	float CountdownDuration;

	// Players the room waits for before the match can start. Zero: no fixed number
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "NetFramework|Room")
	int32 RequiredPlayers = 0;

	virtual void AddPlayerState(APlayerState* PlayerState) override;
	virtual void RemovePlayerState(APlayerState* PlayerState) override;
	
private:
	UPROPERTY(Replicated)
	bool bCountdownActive = false;
	
	UPROPERTY()
	FTimerHandle CountdownTimerHandle;
};
