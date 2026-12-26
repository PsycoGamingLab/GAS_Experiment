#include "VFX/PawnLifeEffectsComponent.h"

#include "AbilitySystem/Attributes/VitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Game/TeamMatchComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GASExp.h"
#include "NetAbilityLinkComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "VFX/PawnLifeEffectsData.h"

namespace
{
	// A child placed in world space while its parent has zero scale loses its offset for good
	FVector GetSafeScale(const FVector& WantedScale)
	{
		constexpr double SmallestScale = 0.001;
		return WantedScale.ComponentMax(FVector(SmallestScale));
	}
}

UPawnLifeEffectsComponent::UPawnLifeEffectsComponent()
{
	// Ticks only while an effect plays
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UPawnLifeEffectsComponent::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	TInlineComponentArray<USceneComponent*> SceneComponents(GetOwner());
	for (USceneComponent* SceneComponent : SceneComponents)
	{
		if (SceneComponent->GetFName() == ScaledComponentName)
		{
			ScaledComponent = SceneComponent;
			break;
		}
	}
	if (!EffectsData || !ScaledComponent)
	{
		UE_LOG(LogGASExp, Error, TEXT("%s: life effects need EffectsData and a scene component named %s"), *GetNameSafe(GetOwner()), *ScaledComponentName.ToString());
		return;
	}

	AbilityLink = GetOwner()->FindComponentByClass<UNetAbilityLinkComponent>();
	if (AbilityLink)
	{
		LinkedHandle = AbilityLink->OnNetAbilityLinkComponent_Initialized.AddUObject(this, &UPawnLifeEffectsComponent::HandleAbilitySystemLinked);
		UnlinkedHandle = AbilityLink->OnNetAbilityLinkComponent_Uninitialized.AddUObject(this, &UPawnLifeEffectsComponent::HandleAbilitySystemUnlinked);
		if (AbilityLink->IsInitialized())
		{
			HandleAbilitySystemLinked();
		}
	}

	bPlaysAppear = IsSpawnedDuringPlay();
	if (bPlaysAppear)
	{
		// The pawn waits for its effects at the first scale of the appear animation
		ScaledComponent->SetRelativeScale3D(GetSafeScale(EffectsData->Appear.GetScaleAt(0.f)));
	}

	TArray<FSoftObjectPath> EffectPaths;
	for (const TSoftObjectPtr<UNiagaraSystem>& Effect : { EffectsData->Appear.Effect, EffectsData->Vanish.Effect })
	{
		if (!Effect.IsNull())
		{
			EffectPaths.Add(Effect.ToSoftObjectPath());
		}
	}
	if (EffectPaths.IsEmpty())
	{
		HandleEffectsLoaded();
		return;
	}
	EffectsHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(EffectPaths), FStreamableDelegate::CreateUObject(this, &UPawnLifeEffectsComponent::HandleEffectsLoaded));
	if (!EffectsHandle)
	{
		// Nothing valid to load: the pawn must still become visible
		HandleEffectsLoaded();
	}
}

void UPawnLifeEffectsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HandleAbilitySystemUnlinked();
	if (AbilityLink)
	{
		AbilityLink->OnNetAbilityLinkComponent_Initialized.Remove(LinkedHandle);
		AbilityLink->OnNetAbilityLinkComponent_Uninitialized.Remove(UnlinkedHandle);
	}
	if (EffectsHandle)
	{
		EffectsHandle->CancelHandle();
		EffectsHandle.Reset();
	}

	Super::EndPlay(EndPlayReason);
}

void UPawnLifeEffectsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ElapsedSeconds += DeltaTime;
	UpdateEffect();
}

bool UPawnLifeEffectsComponent::IsSpawnedDuringPlay() const
{
	// No GameState yet: this client is still loading the map, and the pawn was there before it
	const AGameStateBase* CurrentGameState = GetWorld()->GetGameState();
	if (!CurrentGameState)
	{
		return false;
	}

	// On a map without match rules nothing is locked, so every spawn counts
	const UTeamMatchComponent* TeamMatch = CurrentGameState->FindComponentByClass<UTeamMatchComponent>();
	return !TeamMatch || !TeamMatch->IsInputLocked();
}

void UPawnLifeEffectsComponent::HandleEffectsLoaded()
{
	// Killed while loading: the pawn goes straight to vanish
	bEffectsReady = true;
	if (bPlaysAppear || bVanishing)
	{
		StartEffect();
	}
}

void UPawnLifeEffectsComponent::HandleAbilitySystemLinked()
{
	HandleAbilitySystemUnlinked();

	ObservedAbilitySystem = AbilityLink->GetAbilitySystem();
	if (!ObservedAbilitySystem)
	{
		return;
	}

	LastHealth = ObservedAbilitySystem->GetNumericAttribute(UVitalAttributeSet::GetHealthAttribute());
	HealthHandle = ObservedAbilitySystem->GetGameplayAttributeValueChangeDelegate(UVitalAttributeSet::GetHealthAttribute()).AddUObject(this, &UPawnLifeEffectsComponent::HandleHealthChanged);
}

void UPawnLifeEffectsComponent::HandleAbilitySystemUnlinked()
{
	if (ObservedAbilitySystem)
	{
		ObservedAbilitySystem->GetGameplayAttributeValueChangeDelegate(UVitalAttributeSet::GetHealthAttribute()).Remove(HealthHandle);
		ObservedAbilitySystem = nullptr;
	}
}

void UPawnLifeEffectsComponent::HandleHealthChanged(const FOnAttributeChangeData& ChangeData)
{
	// Only a drop to zero is a death: a new pawn can link before its restored health arrives
	const bool bDied = ChangeData.NewValue <= 0.f && LastHealth > 0.f;
	LastHealth = ChangeData.NewValue;
	if (bDied && !bVanishing)
	{
		bVanishing = true;
		if (bEffectsReady)
		{
			StartEffect();
		}
		OnPawnLifeEffects_VanishStarted.Broadcast();
	}
}

const FPawnLifeEffect& UPawnLifeEffectsComponent::GetCurrentEffect() const
{
	return bVanishing ? EffectsData->Vanish : EffectsData->Appear;
}

void UPawnLifeEffectsComponent::StartEffect()
{
	bParticlesSpawned = false;
	ElapsedSeconds = 0.f;
	SetComponentTickEnabled(true);
	UpdateEffect();
}

void UPawnLifeEffectsComponent::UpdateEffect()
{
	const FPawnLifeEffect& CurrentEffect = GetCurrentEffect();
	ScaledComponent->SetRelativeScale3D(GetSafeScale(CurrentEffect.GetScaleAt(ElapsedSeconds)));

	if (!bParticlesSpawned && ElapsedSeconds >= CurrentEffect.EffectDelay)
	{
		bParticlesSpawned = true;
		SpawnParticles();
	}
	if (ElapsedSeconds >= CurrentEffect.GetDuration())
	{
		SetComponentTickEnabled(false);
	}
}

void UPawnLifeEffectsComponent::SpawnParticles() const
{
	const FPawnLifeEffect& CurrentEffect = GetCurrentEffect();
	if (UNiagaraSystem* EffectSystem = CurrentEffect.Effect.Get())
	{
		const FVector EffectLocation = ScaledComponent->GetComponentLocation() + FVector::UpVector * CurrentEffect.EffectHeight;
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, EffectSystem, EffectLocation);
	}
}
