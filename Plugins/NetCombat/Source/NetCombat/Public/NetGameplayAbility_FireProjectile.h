#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayEffect.h"
#include "NetGameplayAbility_FireProjectile.generated.h"

class UNetProjectileLauncherComponent;

/** Cooldown whose duration comes from the launcher data */
UCLASS()
class NETCOMBAT_API UNetFireCooldownEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UNetFireCooldownEffect();
};

/**
 * One activation is one shot: predicted by the client, validated and spawned by the server.
 * Contract C-18.
 */
UCLASS()
class NETCOMBAT_API UNetGameplayAbility_FireProjectile : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UNetGameplayAbility_FireProjectile();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;

private:
	FGameplayTagContainer FireCooldownTags;
	FDelegateHandle TargetDataHandle;

	UNetProjectileLauncherComponent* GetLauncher() const;

	// Shooter that runs the input: owning client, listen server host or server AI
	void FireLocally(UNetProjectileLauncherComponent* Launcher);

	void HandleClientShot(const FGameplayAbilityTargetDataHandle& TargetData, FGameplayTag ActivationTag);
};
