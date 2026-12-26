// Fill out your copyright notice in the Description page of Project Settings.

#include "GASPlayerState.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/VitalAttributeSet.h"
#include "AbilitySystem/Effects/ProjectileDamageEffect.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UI/OverheadHealthComponent.h"
#include "UObject/UObjectIterator.h"
#include "NetCombatTypes.h"

AGASPlayerState::AGASPlayerState()
{
	// NetFrequency extreme high for the GAS functionality
	SetNetUpdateFrequency(100.f);
	
	// Create ability system component, and set it to be explicitly replicated
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);	
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	//Attributes
	PrimaryAttributeSet = CreateDefaultSubobject<UVitalAttributeSet>(TEXT("PrimaryAttributeSet"));
}

UAbilitySystemComponent* AGASPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AGASPlayerState::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	if (PrimaryAttributeSet)
	{
		PrimaryAttributeSet->OnVitalAttributeSet_HealthDepleted.AddUObject(this, &AGASPlayerState::HandleHealthDepleted);
	}
}

void AGASPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGASPlayerState, TeamId);
}

void AGASPlayerState::SetTeamId(uint8 NewTeamId)
{
	if (HasAuthority() && TeamId != NewTeamId)
	{
		TeamId = NewTeamId;
		OnRep_TeamId();
	}
}

void AGASPlayerState::OnRep_TeamId()
{
	OnGASPlayerState_TeamChanged.Broadcast();
}

void AGASPlayerState::HandleHealthDepleted(AActor* InstigatorActor)
{
	// Usually the PlayerState of the attacker, or its pawn
	const APawn* InstigatorPawn = Cast<APawn>(InstigatorActor);
	AGASPlayerState* KillerPlayerState = InstigatorPawn ? InstigatorPawn->GetPlayerState<AGASPlayerState>() : Cast<AGASPlayerState>(InstigatorActor);
	OnGASPlayerState_Died.Broadcast(this, KillerPlayerState);
}

void AGASPlayerState::RestoreHealth()
{
	if (!HasAuthority() || !PrimaryAttributeSet)
	{
		return;
	}

	// The same instant health effect used for damage: a positive amount heals, the attribute set clamps it
	const FGameplayEffectSpecHandle HealSpec = AbilitySystemComponent->MakeOutgoingSpec(UProjectileDamageEffect::StaticClass(), 1.f, AbilitySystemComponent->MakeEffectContext());
	if (HealSpec.IsValid())
	{
		HealSpec.Data->SetSetByCallerMagnitude(NetCombatTags::Data_Damage, PrimaryAttributeSet->GetMaxHealth());
		AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*HealSpec.Data.Get());
	}
}

void AGASPlayerState::ClientStartRespawnFade_Implementation(float FadeOutSeconds, float FadeInSeconds)
{
	APlayerController* OwningPlayer = GetPlayerController();
	if (!OwningPlayer || !OwningPlayer->PlayerCameraManager)
	{
		return;
	}

	DeadPawn = OwningPlayer->GetPawn();
	if (DeadPawn.IsValid())
	{
		DeadPawn->DisableInput(OwningPlayer);

		// Stops the local movement prediction without waiting for a server correction
		if (const ACharacter* DeadTank = Cast<ACharacter>(DeadPawn.Get()))
		{
			DeadTank->GetCharacterMovement()->DisableMovement();
		}
	}

	RespawnFadeInSeconds = FadeInSeconds;
	bAwaitingRespawn = true;
	GetWorldTimerManager().ClearTimer(RespawnScreenTimer);
	SetRespawnScreenActive(true);
	OnPawnSet.AddUniqueDynamic(this, &AGASPlayerState::HandleRespawnPawnSet);
	OwningPlayer->PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeOutSeconds, FLinearColor::Black, false, true);
}

void AGASPlayerState::HandleRespawnPawnSet(APlayerState* Player, APawn* NewPawn, APawn* OldPawn)
{
	if (!bAwaitingRespawn || !NewPawn || NewPawn == DeadPawn.Get())
	{
		return;
	}

	bAwaitingRespawn = false;
	OnPawnSet.RemoveDynamic(this, &AGASPlayerState::HandleRespawnPawnSet);

	const APlayerController* OwningPlayer = GetPlayerController();
	if (OwningPlayer && OwningPlayer->PlayerCameraManager)
	{
		OwningPlayer->PlayerCameraManager->StartCameraFade(1.f, 0.f, RespawnFadeInSeconds, FLinearColor::Black, false, false);
	}

	// Purely cosmetic delay: the bars are drawn above the camera fade, so they come back once it is over
	GetWorldTimerManager().SetTimer(RespawnScreenTimer, this, &AGASPlayerState::HandleRespawnFadeInFinished, FMath::Max(RespawnFadeInSeconds, 0.01f), false);
}

void AGASPlayerState::HandleRespawnFadeInFinished()
{
	SetRespawnScreenActive(false);
}

void AGASPlayerState::SetRespawnScreenActive(bool bActive)
{
	bRespawnScreenActive = bActive;
	for (TObjectIterator<UOverheadHealthComponent> ComponentIterator; ComponentIterator; ++ComponentIterator)
	{
		if (ComponentIterator->GetWorld() == GetWorld())
		{
			ComponentIterator->RefreshVisibility();
		}
	}
}
