#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PawnLifeEffectsComponent.generated.h"

class UAbilitySystemComponent;
class UNetAbilityLinkComponent;
class UPawnLifeEffectsData;
class USceneComponent;
struct FOnAttributeChangeData;
struct FPawnLifeEffect;
struct FStreamableHandle;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPawnLifeEffectsVanishStarted);

/**
 * Add it to any pawn with a UNetAbilityLinkComponent: it plays an effect when the pawn appears and when it dies.
 * Pawns placed before the match starts skip the appear effect: they are simply there.
 * Cosmetic only. Every machine starts it from the spawned pawn and its replicated health, nothing else is sent.
 */
UCLASS(ClassGroup = (VFX), meta = (BlueprintSpawnableComponent))
class GASEXP_API UPawnLifeEffectsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPawnLifeEffectsComponent();

	// For other presentation that ends with the pawn, such as its engine sound
	UPROPERTY(BlueprintAssignable, Category = "Life Effects")
	FOnPawnLifeEffectsVanishStarted OnPawnLifeEffects_VanishStarted;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Life Effects")
	TObjectPtr<UPawnLifeEffectsData> EffectsData;

	// Parent of all the visible parts, placed on the ground. It must not carry collision
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Life Effects")
	FName ScaledComponentName;

private:
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> ScaledComponent;

	UPROPERTY(Transient)
	TObjectPtr<UNetAbilityLinkComponent> AbilityLink;

	UPROPERTY(Transient)
	TObjectPtr<UAbilitySystemComponent> ObservedAbilitySystem;

	TSharedPtr<FStreamableHandle> EffectsHandle;
	FDelegateHandle LinkedHandle;
	FDelegateHandle UnlinkedHandle;
	FDelegateHandle HealthHandle;

	float LastHealth = 0.f;
	float ElapsedSeconds = 0.f;
	bool bEffectsReady = false;
	bool bPlaysAppear = true;
	bool bVanishing = false;
	bool bParticlesSpawned = false;

	const FPawnLifeEffect& GetCurrentEffect() const;
	bool IsSpawnedDuringPlay() const;
	void HandleEffectsLoaded();
	void HandleAbilitySystemLinked();
	void HandleAbilitySystemUnlinked();
	void HandleHealthChanged(const FOnAttributeChangeData& ChangeData);
	void StartEffect();
	void UpdateEffect();
	void SpawnParticles() const;
};
