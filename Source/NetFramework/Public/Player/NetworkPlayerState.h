// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Utilities/NetworkingTypes.h"
#include "NetworkPlayerState.generated.h"

class UPawnData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLobbyPlayerStateChange, ELobbyPlayerState,NewLobbyPlayerState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSelectedClassChanged, const UPawnData*, NewSelectedClass);
/**
 *
 */
UCLASS()
class NETFRAMEWORK_API ANetworkPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	UPROPERTY(ReplicatedUsing=OnRep_Ready)
	ELobbyPlayerState LobbyPlayerState = ELobbyPlayerState::EUnready;

	// protected:
	// UPROPERTY(ReplicatedUsing=OnRep_PawnData)
	// TObjectPtr<const UPawnData> PawnData;

	UFUNCTION()
	void OnRep_Ready() const;

	UFUNCTION(BlueprintCallable, Category = "Networking|Pawn")
	void SetLobbyPlayerState(ELobbyPlayerState NewLobbyPlayerState);

	UFUNCTION(Server,Reliable, Category = "Networking|Pawn")
	void ServerSetLobbyPlayerState(ELobbyPlayerState NewLobbyPlayerState);

	// The server validates the requested PawnData (see ANetworkGameMode::IsPawnDataSelectable) before accepting it
	UFUNCTION(Server, Reliable, WithValidation, Category = "Networking|Pawn")
	void ServerSetSelectedClass(const UPawnData* PawnData);

	UFUNCTION(BlueprintCallable, Category = "Networking|Pawn")
	void SetSelectedClass(const UPawnData* PawnData);

	UPROPERTY(BlueprintAssignable)
	FOnLobbyPlayerStateChange OnLobbyPlayerStateChange;

	// Fires on the server and on every client when the selected PawnData changes.
	// Late subscribers must read GetSelectedClass() first: the value may already be set.
	UPROPERTY(BlueprintAssignable, Category = "Networking|Pawn")
	FOnSelectedClassChanged OnSelectedClassChanged;

	UFUNCTION(BlueprintCallable, Category = "Networking|Pawn")
	const UPawnData* GetSelectedClass() const {return SelectedClass;}

protected:
	virtual void PostInitializeComponents() override;
	virtual void CopyProperties(APlayerState* PlayerState) override;

private:
	// Replicated so every machine can apply the chosen appearance to this player's pawn
	UPROPERTY(ReplicatedUsing = OnRep_SelectedClass)
	TObjectPtr<const UPawnData> SelectedClass;

	UFUNCTION()
	void OnRep_SelectedClass();

	// Called by the engine, on server and clients, whenever the pawn linked to this PlayerState changes
	UFUNCTION()
	void HandlePawnSet(APlayerState* Player, APawn* NewPawn, APawn* OldPawn);

	// Pushes the selected PawnData to the appearance component of the given pawn, if it has one
	void ApplyAppearanceToPawn(APawn* TargetPawn) const;
};
