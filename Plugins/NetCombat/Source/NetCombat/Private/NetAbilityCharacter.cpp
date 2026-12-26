#include "NetAbilityCharacter.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "NetAbilityLinkComponent.h"
#include "NetCombatTargetComponent.h"

ANetAbilityCharacter::ANetAbilityCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AbilityLink = CreateDefaultSubobject<UNetAbilityLinkComponent>(TEXT("AbilityLink"));
	CombatTarget = CreateDefaultSubobject<UNetCombatTargetComponent>(TEXT("CombatTarget"));
}

UAbilitySystemComponent* ANetAbilityCharacter::GetAbilitySystemComponent() const
{
	return AbilityLink ? AbilityLink->GetAbilitySystem() : nullptr;
}

void ANetAbilityCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Actors with their own ASC do not need to wait for a PlayerState
	const UWorld* World = GetWorld();
	if (World && World->IsGameWorld() && FindComponentByClass<UAbilitySystemComponent>())
	{
		AbilityLink->ResolveAndInitialize(this);
	}
}

void ANetAbilityCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	AbilityLink->ResolveAndInitialize(this);
	AbilityLink->RefreshActorInfo(this);
}

void ANetAbilityCharacter::UnPossessed()
{
	// Only an ASC that lives elsewhere (PlayerState) is released
	const UAbilitySystemComponent* LinkedAbilitySystem = AbilityLink->GetAbilitySystem();
	if (LinkedAbilitySystem && LinkedAbilitySystem->GetOwner() != this)
	{
		AbilityLink->UninitializeFromAbilitySystem();
	}

	Super::UnPossessed();
}

void ANetAbilityCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	const UAbilitySystemComponent* LinkedAbilitySystem = AbilityLink->GetAbilitySystem();
	if (GetPlayerState())
	{
		AbilityLink->ResolveAndInitialize(this);
	}
	else if (LinkedAbilitySystem && LinkedAbilitySystem->GetOwner() != this)
	{
		AbilityLink->UninitializeFromAbilitySystem();
	}
}

void ANetAbilityCharacter::OnRep_Controller()
{
	Super::OnRep_Controller();

	// The controller may arrive after the PlayerState
	AbilityLink->RefreshActorInfo(this);
}
