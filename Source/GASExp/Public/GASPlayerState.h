// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/Attributes/VitalAttributeSet.h"
#include "Player/NetworkPlayerState.h"
#include "GASPlayerState.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnGASPlayerStateTeamChanged);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnGASPlayerStateDied, class AGASPlayerState* /*DeadPlayerState*/, class AGASPlayerState* /*KillerPlayerState*/);

/**
 * Shared networking PlayerState extended with the AbilitySystemComponent and attribute sets
 */
UCLASS()
class GASEXP_API AGASPlayerState : public ANetworkPlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()
public:
	AGASPlayerState();	

	static constexpr uint8 NoTeam = 255;

	// Fires on the server and on every client. Late subscribers read GetTeamId() first
	FOnGASPlayerStateTeamChanged OnGASPlayerState_TeamChanged;

	// Server only. The killer is null when unknown
	FOnGASPlayerStateDied OnGASPlayerState_Died;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Team")
	uint8 GetTeamId() const { return TeamId; }

	// Server only
	void SetTeamId(uint8 NewTeamId);

	// Server only: fills health back to the maximum
	void RestoreHealth();

	// Fades the owning player's screen to black and fades it back in when the new pawn arrives
	UFUNCTION(Client, Reliable)
	void ClientStartRespawnFade(float FadeOutSeconds, float FadeInSeconds);

	// Local player only: true while the screen is black for a respawn
	bool IsRespawnScreenActive() const { return bRespawnScreenActive; }

	virtual void PostInitializeComponents() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;	

	protected:
	
	UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "Abilities")
	UAbilitySystemComponent* AbilitySystemComponent;
	
	/*
	* ATTRIBUTES
	*/
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Abilities")
	TObjectPtr<UVitalAttributeSet> PrimaryAttributeSet;

private:
	UPROPERTY(ReplicatedUsing = OnRep_TeamId)
	uint8 TeamId = NoTeam;

	UPROPERTY(Transient)
	TWeakObjectPtr<APawn> DeadPawn;

	float RespawnFadeInSeconds = 0.f;
	bool bAwaitingRespawn = false;
	bool bRespawnScreenActive = false;
	FTimerHandle RespawnScreenTimer;

	void SetRespawnScreenActive(bool bActive);
	void HandleRespawnFadeInFinished();

	UFUNCTION()
	void OnRep_TeamId();

	UFUNCTION()
	void HandleRespawnPawnSet(APlayerState* Player, APawn* NewPawn, APawn* OldPawn);

	void HandleHealthDepleted(AActor* InstigatorActor);
};
