#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "OverheadHealthComponent.generated.h"

class AGASPlayerState;
class UAbilitySystemComponent;
class UNetAbilityLinkComponent;
class UNetCombatTargetComponent;
struct FOnAttributeChangeData;

/**
 * Add it to any pawn with a UNetAbilityLinkComponent to show its health overhead.
 * It reads the replicated attributes and pushes them to a UOverheadHealthWidget.
 */
UCLASS(ClassGroup = (UI), meta = (BlueprintSpawnableComponent))
class GASEXP_API UOverheadHealthComponent : public UWidgetComponent
{
	GENERATED_BODY()

public:
	UOverheadHealthComponent();

	// Visible only with health left and while the local screen is not black for a respawn
	void RefreshVisibility();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UNetAbilityLinkComponent> AbilityLink;

	UPROPERTY(Transient)
	TObjectPtr<UAbilitySystemComponent> ObservedAbilitySystem;

	UPROPERTY(Transient)
	TObjectPtr<AGASPlayerState> ObservedPlayerState;

	UPROPERTY(Transient)
	TObjectPtr<UNetCombatTargetComponent> CombatTarget;

	FDelegateHandle PredictionHandle;
	float LastReplicatedHealth = 0.f;

	FDelegateHandle LinkedHandle;
	FDelegateHandle UnlinkedHandle;
	FDelegateHandle HealthHandle;
	FDelegateHandle MaxHealthHandle;
	FDelegateHandle TeamHandle;

	void HandleAbilitySystemLinked();
	void HandleAbilitySystemUnlinked();
	void HandleHealthChanged(const FOnAttributeChangeData& ChangeData);
	void HandleTeamChanged();
	void HandlePredictedDamageChanged();
	void PushHealth(bool bAnimate);
};
