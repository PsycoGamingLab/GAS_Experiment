// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "NetworkGameMode.generated.h"

class UPawnData;

/**
 *
 */
UCLASS()
class NETFRAMEWORK_API ANetworkGameMode : public AGameMode
{
	GENERATED_BODY()

public:

	ANetworkGameMode();

	UFUNCTION(BlueprintCallable,Category="NetFramework|Game|NetworkGameMode")
	void StartMatchTraveler();

	// PawnData assets a client is allowed to select. Empty list = every PawnData is accepted.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NetFramework|Game|NetworkGameMode")
	TArray<TSoftObjectPtr<UPawnData>> SelectablePawnData;

	// Server-side check used to validate a client's PawnData selection
	UFUNCTION(BlueprintCallable,Category="NetFramework|Game|NetworkGameMode")
	bool IsPawnDataSelectable(const UPawnData* PawnData) const;

protected:
	// Uses the PawnClass of the PawnData selected in the PlayerState (copied through seamless travel via CopyProperties)
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual void GetSeamlessTravelActorList(bool bToTransition, TArray<AActor*>& ActorList) override;
	virtual void HandleSeamlessTravelPlayer(AController*& C) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override;
};
