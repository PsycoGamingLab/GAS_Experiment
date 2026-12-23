#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NetAbilityLinkComponent.generated.h"

class APawn;
class UAbilitySystemComponent;

DECLARE_MULTICAST_DELEGATE(FOnNetAbilityLinkComponentEvent);

/**
 * Links its owner (the avatar) to an AbilitySystemComponent and reports when the link is ready.
 * This is the only place that calls InitAbilityActorInfo. Contract C-14.
 */
UCLASS(ClassGroup = (NetCombat), meta = (BlueprintSpawnableComponent))
class NETCOMBAT_API UNetAbilityLinkComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNetAbilityLinkComponent();

	// EV-12 and EV-13. Late subscribers check IsInitialized() first, then bind
	FOnNetAbilityLinkComponentEvent OnNetAbilityLinkComponent_Initialized;
	FOnNetAbilityLinkComponentEvent OnNetAbilityLinkComponent_Uninitialized;

	void InitializeWithAbilitySystem(UAbilitySystemComponent* NewAbilitySystem, AActor* AbilityOwnerActor);
	void UninitializeFromAbilitySystem();

	// Uses the ASC of the pawn's PlayerState, or the pawn's own ASC. Does nothing if neither exists yet
	void ResolveAndInitialize(APawn* AvatarPawn);

	// Call when the controller of the avatar arrives or changes
	void RefreshActorInfo(APawn* AvatarPawn);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "NetCombat|Ability")
	bool IsInitialized() const { return LinkedAbilitySystem != nullptr; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "NetCombat|Ability")
	UAbilitySystemComponent* GetAbilitySystem() const { return LinkedAbilitySystem; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UAbilitySystemComponent> LinkedAbilitySystem;
};
