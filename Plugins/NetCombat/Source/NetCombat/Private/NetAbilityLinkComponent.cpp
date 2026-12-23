#include "NetAbilityLinkComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UNetAbilityLinkComponent::UNetAbilityLinkComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UNetAbilityLinkComponent::InitializeWithAbilitySystem(UAbilitySystemComponent* NewAbilitySystem, AActor* AbilityOwnerActor)
{
	if (!IsValid(NewAbilitySystem) || !IsValid(AbilityOwnerActor) || NewAbilitySystem == LinkedAbilitySystem)
	{
		return;
	}

	UninitializeFromAbilitySystem();

	LinkedAbilitySystem = NewAbilitySystem;
	LinkedAbilitySystem->InitAbilityActorInfo(AbilityOwnerActor, GetOwner());
	OnNetAbilityLinkComponent_Initialized.Broadcast();
}

void UNetAbilityLinkComponent::UninitializeFromAbilitySystem()
{
	if (!LinkedAbilitySystem)
	{
		return;
	}

	// Broadcast while the ASC is still reachable, so consumers can remove what they added
	OnNetAbilityLinkComponent_Uninitialized.Broadcast();

	// A newer avatar may already have taken the ASC
	if (IsValid(LinkedAbilitySystem) && LinkedAbilitySystem->GetAvatarActor() == GetOwner())
	{
		LinkedAbilitySystem->SetAvatarActor(nullptr);
	}

	LinkedAbilitySystem = nullptr;
}

void UNetAbilityLinkComponent::ResolveAndInitialize(APawn* AvatarPawn)
{
	if (!IsValid(AvatarPawn))
	{
		return;
	}

	APlayerState* AvatarPlayerState = AvatarPawn->GetPlayerState();
	if (UAbilitySystemComponent* PlayerAbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(AvatarPlayerState))
	{
		InitializeWithAbilitySystem(PlayerAbilitySystem, AvatarPlayerState);
	}
	else if (UAbilitySystemComponent* OwnAbilitySystem = AvatarPawn->FindComponentByClass<UAbilitySystemComponent>())
	{
		InitializeWithAbilitySystem(OwnAbilitySystem, AvatarPawn);
	}
}

void UNetAbilityLinkComponent::RefreshActorInfo(APawn* AvatarPawn)
{
	if (LinkedAbilitySystem)
	{
		LinkedAbilitySystem->RefreshAbilityActorInfo();
	}
	else
	{
		ResolveAndInitialize(AvatarPawn);
	}
}

void UNetAbilityLinkComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UninitializeFromAbilitySystem();
	Super::EndPlay(EndPlayReason);
}
