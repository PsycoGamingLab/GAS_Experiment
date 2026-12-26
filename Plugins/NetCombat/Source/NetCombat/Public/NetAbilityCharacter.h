#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "NetAbilityCharacter.generated.h"

class UNetAbilityLinkComponent;
class UNetCombatTargetComponent;

/** Character base that links to its AbilitySystemComponent. It knows nothing about combat. Contract C-15. */
UCLASS(Abstract, Blueprintable)
class NETCOMBAT_API ANetAbilityCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ANetAbilityCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	virtual void PostInitializeComponents() override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;
	virtual void OnRep_PlayerState() override;
	virtual void OnRep_Controller() override;

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NetCombat|Ability", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNetAbilityLinkComponent> AbilityLink;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NetCombat|Target", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNetCombatTargetComponent> CombatTarget;
};
