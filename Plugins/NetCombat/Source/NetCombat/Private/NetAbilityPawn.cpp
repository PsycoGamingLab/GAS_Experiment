#include "NetAbilityPawn.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "NetAbilityLinkComponent.h"
#include "NetCombatTargetComponent.h"

ANetAbilityPawn::ANetAbilityPawn()
{
	AbilityLink = CreateDefaultSubobject<UNetAbilityLinkComponent>(TEXT("AbilityLink"));
	CombatTarget = CreateDefaultSubobject<UNetCombatTargetComponent>(TEXT("CombatTarget"));
}

UAbilitySystemComponent* ANetAbilityPawn::GetAbilitySystemComponent() const
{
	return AbilityLink ? AbilityLink->GetAbilitySystem() : nullptr;
}

void ANetAbilityPawn::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Actors with their own ASC do not need to wait for a PlayerState
	const UWorld* World = GetWorld();
	if (World && World->IsGameWorld() && FindComponentByClass<UAbilitySystemComponent>())
	{
		AbilityLink->ResolveAndInitialize(this);
	}
}

void ANetAbilityPawn::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	AbilityLink->ResolveAndInitialize(this);
	AbilityLink->RefreshActorInfo(this);
}

void ANetAbilityPawn::UnPossessed()
{
	// Only an ASC that lives elsewhere (PlayerState) is released
	const UAbilitySystemComponent* LinkedAbilitySystem = AbilityLink->GetAbilitySystem();
	if (LinkedAbilitySystem && LinkedAbilitySystem->GetOwner() != this)
	{
		AbilityLink->UninitializeFromAbilitySystem();
	}

	Super::UnPossessed();
}

void ANetAbilityPawn::OnRep_PlayerState()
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

void ANetAbilityPawn::OnRep_Controller()
{
	Super::OnRep_Controller();

	// The controller may arrive after the PlayerState
	AbilityLink->RefreshActorInfo(this);
}
