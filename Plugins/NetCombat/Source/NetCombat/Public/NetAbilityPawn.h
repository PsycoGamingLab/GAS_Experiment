#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Pawn.h"
#include "NetAbilityPawn.generated.h"

class UNetAbilityLinkComponent;
class UNetCombatTargetComponent;

/** Same as ANetAbilityCharacter, for pawns that are not characters. Contract C-16. */
UCLASS(Abstract, Blueprintable)
class NETCOMBAT_API ANetAbilityPawn : public APawn, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ANetAbilityPawn();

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
