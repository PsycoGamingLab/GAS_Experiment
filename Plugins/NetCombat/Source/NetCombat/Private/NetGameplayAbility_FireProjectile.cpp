#include "NetGameplayAbility_FireProjectile.h"

#include "AbilitySystemComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "NetCombatTypes.h"
#include "NetProjectile.h"
#include "NetProjectileLauncherComponent.h"
#include "NetProjectileLauncherData.h"

UNetFireCooldownEffect::UNetFireCooldownEffect()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;

	FSetByCallerFloat CooldownDuration;
	CooldownDuration.DataTag = NetCombatTags::Data_CooldownDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(CooldownDuration);
}

UNetGameplayAbility_FireProjectile::UNetGameplayAbility_FireProjectile()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	bRetriggerInstancedAbility = true;
	CooldownGameplayEffectClass = UNetFireCooldownEffect::StaticClass();
	FireCooldownTags.AddTag(NetCombatTags::Cooldown_Fire);
	ActivationBlockedTags.AddTag(NetCombatTags::State_CannotFire);
}

const FGameplayTagContainer* UNetGameplayAbility_FireProjectile::GetCooldownTags() const
{
	return &FireCooldownTags;
}

void UNetGameplayAbility_FireProjectile::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	const UNetProjectileLauncherComponent* Launcher = GetLauncher();
	if (!Launcher || !Launcher->GetLauncherData())
	{
		return;
	}

	const FGameplayEffectSpecHandle CooldownSpec = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo, CooldownGameplayEffectClass, GetAbilityLevel(Handle, ActorInfo));
	if (CooldownSpec.IsValid())
	{
		CooldownSpec.Data->DynamicGrantedTags.AppendTags(FireCooldownTags);
		CooldownSpec.Data->SetSetByCallerMagnitude(NetCombatTags::Data_CooldownDuration, Launcher->GetLauncherData()->CooldownSeconds);
		ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, CooldownSpec);
	}
}

UNetProjectileLauncherComponent* UNetGameplayAbility_FireProjectile::GetLauncher() const
{
	return Cast<UNetProjectileLauncherComponent>(GetCurrentSourceObject());
}

void UNetGameplayAbility_FireProjectile::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UNetProjectileLauncherComponent* Launcher = GetLauncher();
	if (!Launcher || !Launcher->GetLauncherData())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (IsLocallyControlled())
	{
		FireLocally(Launcher);
		return;
	}

	// Server copy of a remote shooter: wait for the aim, which may already be here
	UAbilitySystemComponent* AbilitySystem = ActorInfo->AbilitySystemComponent.Get();
	const FPredictionKey ActivationKey = ActivationInfo.GetActivationPredictionKey();
	TargetDataHandle = AbilitySystem->AbilityTargetDataSetDelegate(Handle, ActivationKey).AddUObject(this, &UNetGameplayAbility_FireProjectile::HandleClientShot);
	AbilitySystem->CallReplicatedTargetDataDelegatesIfSet(Handle, ActivationKey);
}

void UNetGameplayAbility_FireProjectile::FireLocally(UNetProjectileLauncherComponent* Launcher)
{
	if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	const uint16 ShotId = Launcher->TakeNextShotId();
	const FVector Origin = Launcher->GetMuzzleLocation();
	const FVector Direction = Launcher->GetPendingAimDirection();

	if (HasAuthority(&CurrentActivationInfo))
	{
		Launcher->SpawnProjectile(Origin, Direction, ShotId, false);
	}
	else
	{
		Launcher->SpawnFakeProjectile(Origin, Direction, ShotId);

		FPredictionKey ActivationKey = CurrentActivationInfo.GetActivationPredictionKey();
		ActivationKey.NewRejectedDelegate().BindUObject(Launcher, &UNetProjectileLauncherComponent::HandleShotRejected, ShotId);

		FNetShotTargetData* ShotData = new FNetShotTargetData();
		ShotData->Origin = Origin;
		ShotData->Direction = Direction;
		ShotData->ShotId = ShotId;
		const FGameplayAbilityTargetDataHandle TargetData(ShotData);

		UAbilitySystemComponent* AbilitySystem = CurrentActorInfo->AbilitySystemComponent.Get();
		AbilitySystem->CallServerSetReplicatedTargetData(CurrentSpecHandle, ActivationKey, TargetData, FGameplayTag(), AbilitySystem->ScopedPredictionKey);
	}

	Launcher->NotifyShotFired(ShotId);

	// The server ends its own copy after receiving the aim
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, false);
}

void UNetGameplayAbility_FireProjectile::HandleClientShot(const FGameplayAbilityTargetDataHandle& TargetData, FGameplayTag ActivationTag)
{
	UAbilitySystemComponent* AbilitySystem = CurrentActorInfo->AbilitySystemComponent.Get();
	UNetProjectileLauncherComponent* Launcher = GetLauncher();

	const FGameplayAbilityTargetData* ReceivedData = TargetData.Get(0);
	const bool bIsShotData = ReceivedData && ReceivedData->GetScriptStruct() == FNetShotTargetData::StaticStruct();
	const FNetShotTargetData ShotData = bIsShotData ? *static_cast<const FNetShotTargetData*>(ReceivedData) : FNetShotTargetData();
	AbilitySystem->ConsumeClientReplicatedTargetData(CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey());

	if (!Launcher || !Launcher->GetLauncherData() || !bIsShotData)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	const UNetProjectileLauncherData* LauncherData = Launcher->GetLauncherData();
	const FVector Origin = ShotData.Origin;
	const FVector Direction = FVector(ShotData.Direction).GetSafeNormal();
	const bool bIsValidShot = !Origin.ContainsNaN() && !Direction.ContainsNaN() && !Direction.IsNearlyZero()
		&& FVector::DistSquared(Origin, Launcher->GetMuzzleLocation()) <= FMath::Square(LauncherData->MaxOriginError)
		&& Launcher->AcceptClientShotId(ShotData.ShotId);

	if (!bIsValidShot || !CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
	{
		UE_LOG(LogNetCombat, Warning, TEXT("Rejected shot %d of %s"), ShotData.ShotId, *GetNameSafe(Launcher->GetOwner()));
		Launcher->ClientRejectShot(ShotData.ShotId);
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	if (ANetProjectile* Projectile = Launcher->SpawnProjectile(Origin, Direction, ShotData.ShotId, false))
	{
		// The ping is measured by the server: a client timestamp is never trusted
		const APawn* ShooterPawn = Cast<APawn>(Launcher->GetOwner());
		const APlayerState* ShooterPlayerState = ShooterPawn ? ShooterPawn->GetPlayerState() : nullptr;
		const float HalfPingSeconds = ShooterPlayerState ? ShooterPlayerState->GetPingInMilliseconds() * 0.0005f : 0.f;
		const float ForwardSeconds = FMath::Min(HalfPingSeconds, LauncherData->MaxForwardSeconds);

		// Rollback: the shooter saw the others one round trip late, minus the catch-up of the projectile
		const float RewindSeconds = 2.f * HalfPingSeconds - ForwardSeconds + LauncherData->ProxyViewDelaySeconds;
		Projectile->SetRewindSeconds(FMath::Clamp(RewindSeconds, 0.f, LauncherData->MaxRewindSeconds));
		Projectile->AdvanceShot(ForwardSeconds);
	}

	Launcher->NotifyShotFired(ShotData.ShotId);
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UNetGameplayAbility_FireProjectile::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (TargetDataHandle.IsValid() && ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		ActorInfo->AbilitySystemComponent->AbilityTargetDataSetDelegate(Handle, ActivationInfo.GetActivationPredictionKey()).Remove(TargetDataHandle);
		TargetDataHandle.Reset();
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
