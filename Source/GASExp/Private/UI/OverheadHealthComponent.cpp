#include "UI/OverheadHealthComponent.h"

#include "AbilitySystem/Attributes/VitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GASPlayerState.h"
#include "NetAbilityLinkComponent.h"
#include "NetCombatTargetComponent.h"
#include "UI/OverheadHealthWidget.h"

UOverheadHealthComponent::UOverheadHealthComponent()
{
	SetWidgetSpace(EWidgetSpace::Screen);
	SetDrawAtDesiredSize(true);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void UOverheadHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// Hidden until there is something to show
	SetVisibility(false);

	CombatTarget = GetOwner()->FindComponentByClass<UNetCombatTargetComponent>();
	if (CombatTarget)
	{
		PredictionHandle = CombatTarget->OnNetCombatTarget_PredictedDamageChanged.AddUObject(this, &UOverheadHealthComponent::HandlePredictedDamageChanged);
	}

	AbilityLink = GetOwner()->FindComponentByClass<UNetAbilityLinkComponent>();
	if (!AbilityLink)
	{
		return;
	}

	LinkedHandle = AbilityLink->OnNetAbilityLinkComponent_Initialized.AddUObject(this, &UOverheadHealthComponent::HandleAbilitySystemLinked);
	UnlinkedHandle = AbilityLink->OnNetAbilityLinkComponent_Uninitialized.AddUObject(this, &UOverheadHealthComponent::HandleAbilitySystemUnlinked);
	if (AbilityLink->IsInitialized())
	{
		HandleAbilitySystemLinked();
	}
}

void UOverheadHealthComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HandleAbilitySystemUnlinked();
	if (CombatTarget)
	{
		CombatTarget->OnNetCombatTarget_PredictedDamageChanged.Remove(PredictionHandle);
	}
	if (AbilityLink)
	{
		AbilityLink->OnNetAbilityLinkComponent_Initialized.Remove(LinkedHandle);
		AbilityLink->OnNetAbilityLinkComponent_Uninitialized.Remove(UnlinkedHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void UOverheadHealthComponent::HandleAbilitySystemLinked()
{
	HandleAbilitySystemUnlinked();

	ObservedAbilitySystem = AbilityLink->GetAbilitySystem();
	if (!ObservedAbilitySystem)
	{
		return;
	}

	HealthHandle = ObservedAbilitySystem->GetGameplayAttributeValueChangeDelegate(UVitalAttributeSet::GetHealthAttribute()).AddUObject(this, &UOverheadHealthComponent::HandleHealthChanged);
	MaxHealthHandle = ObservedAbilitySystem->GetGameplayAttributeValueChangeDelegate(UVitalAttributeSet::GetMaxHealthAttribute()).AddUObject(this, &UOverheadHealthComponent::HandleHealthChanged);

	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	ObservedPlayerState = OwnerPawn ? OwnerPawn->GetPlayerState<AGASPlayerState>() : nullptr;
	if (ObservedPlayerState)
	{
		TeamHandle = ObservedPlayerState->OnGASPlayerState_TeamChanged.AddUObject(this, &UOverheadHealthComponent::HandleTeamChanged);
	}

	LastReplicatedHealth = ObservedAbilitySystem->GetNumericAttribute(UVitalAttributeSet::GetHealthAttribute());
	PushHealth(false);
}

void UOverheadHealthComponent::HandleAbilitySystemUnlinked()
{
	if (ObservedAbilitySystem)
	{
		ObservedAbilitySystem->GetGameplayAttributeValueChangeDelegate(UVitalAttributeSet::GetHealthAttribute()).Remove(HealthHandle);
		ObservedAbilitySystem->GetGameplayAttributeValueChangeDelegate(UVitalAttributeSet::GetMaxHealthAttribute()).Remove(MaxHealthHandle);
		ObservedAbilitySystem = nullptr;
	}
	if (ObservedPlayerState)
	{
		ObservedPlayerState->OnGASPlayerState_TeamChanged.Remove(TeamHandle);
		ObservedPlayerState = nullptr;
	}
}

void UOverheadHealthComponent::HandlePredictedDamageChanged()
{
	PushHealth(true);
}

void UOverheadHealthComponent::HandleHealthChanged(const FOnAttributeChangeData& ChangeData)
{
	if (ObservedAbilitySystem)
	{
		const float ReplicatedHealth = ObservedAbilitySystem->GetNumericAttribute(UVitalAttributeSet::GetHealthAttribute());
		if (CombatTarget && ReplicatedHealth < LastReplicatedHealth)
		{
			CombatTarget->ConfirmDamage(LastReplicatedHealth - ReplicatedHealth);
		}
		LastReplicatedHealth = ReplicatedHealth;
	}
	PushHealth(true);
}

void UOverheadHealthComponent::HandleTeamChanged()
{
	UOverheadHealthWidget* HealthWidget = Cast<UOverheadHealthWidget>(GetUserWidgetObject());
	if (HealthWidget && ObservedPlayerState)
	{
		// Player-typed names are shown as they are
		HealthWidget->SetDisplayedName(FText::FromString(ObservedPlayerState->GetPlayerName()));
		HealthWidget->SetTeam(ObservedPlayerState->GetTeamId() == AGASPlayerState::NoTeam ? INDEX_NONE : ObservedPlayerState->GetTeamId());
	}
}

void UOverheadHealthComponent::PushHealth(bool bAnimate)
{
	UOverheadHealthWidget* HealthWidget = Cast<UOverheadHealthWidget>(GetUserWidgetObject());
	if (!HealthWidget || !ObservedAbilitySystem)
	{
		return;
	}

	// The player name may replicate after the first push
	HandleTeamChanged();

	const float Health = ObservedAbilitySystem->GetNumericAttribute(UVitalAttributeSet::GetHealthAttribute());
	const float MaxHealth = ObservedAbilitySystem->GetNumericAttribute(UVitalAttributeSet::GetMaxHealthAttribute());
	// Presentation only: death and visibility follow the replicated value
	const float PredictedDamage = CombatTarget ? CombatTarget->GetPredictedDamage() : 0.f;
	HealthWidget->SetHealth(FMath::Max(Health - PredictedDamage, 0.f), MaxHealth, bAnimate);
	RefreshVisibility();
}

void UOverheadHealthComponent::RefreshVisibility()
{
	const bool bHasHealth = ObservedAbilitySystem && ObservedAbilitySystem->GetNumericAttribute(UVitalAttributeSet::GetHealthAttribute()) > 0.f;

	const APlayerController* LocalPlayerOwner = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const AGASPlayerState* LocalPlayerState = LocalPlayerOwner ? LocalPlayerOwner->GetPlayerState<AGASPlayerState>() : nullptr;

	SetVisibility(bHasHealth && !(LocalPlayerState && LocalPlayerState->IsRespawnScreenActive()));
}
