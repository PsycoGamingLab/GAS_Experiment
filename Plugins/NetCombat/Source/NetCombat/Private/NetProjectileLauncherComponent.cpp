#include "NetProjectileLauncherComponent.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "NetAbilityLinkComponent.h"
#include "NetCombatTargetComponent.h"
#include "NetCombatTypes.h"
#include "NetGameplayAbility_FireProjectile.h"
#include "NetProjectile.h"
#include "NetProjectileLauncherData.h"

UNetProjectileLauncherComponent::UNetProjectileLauncherComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UNetProjectileLauncherComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* LauncherOwner = GetOwner();
	if (!MuzzleComponent && !MuzzleComponentName.IsNone())
	{
		TInlineComponentArray<USceneComponent*> SceneComponents(LauncherOwner);
		for (USceneComponent* SceneComponent : SceneComponents)
		{
			if (SceneComponent->GetFName() == MuzzleComponentName)
			{
				MuzzleComponent = SceneComponent;
				break;
			}
		}
	}

	AbilityLink = LauncherOwner->FindComponentByClass<UNetAbilityLinkComponent>();
	if (!AbilityLink || !LauncherData)
	{
		UE_LOG(LogNetCombat, Error, TEXT("%s: the projectile launcher needs a UNetAbilityLinkComponent and a LauncherData"), *GetNameSafe(LauncherOwner));
		return;
	}

	LinkedHandle = AbilityLink->OnNetAbilityLinkComponent_Initialized.AddUObject(this, &UNetProjectileLauncherComponent::HandleAbilitySystemLinked);
	UnlinkedHandle = AbilityLink->OnNetAbilityLinkComponent_Uninitialized.AddUObject(this, &UNetProjectileLauncherComponent::HandleAbilitySystemUnlinked);
	if (AbilityLink->IsInitialized())
	{
		HandleAbilitySystemLinked();
	}
}

void UNetProjectileLauncherComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HandleAbilitySystemUnlinked();
	if (AbilityLink)
	{
		AbilityLink->OnNetAbilityLinkComponent_Initialized.Remove(LinkedHandle);
		AbilityLink->OnNetAbilityLinkComponent_Uninitialized.Remove(UnlinkedHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void UNetProjectileLauncherComponent::HandleAbilitySystemLinked()
{
	UAbilitySystemComponent* AbilitySystem = AbilityLink->GetAbilitySystem();
	if (!GetOwner()->HasAuthority() || !AbilitySystem || GrantedAbilityHandle.IsValid() || !LauncherData->FireAbilityClass)
	{
		return;
	}

	GrantedAbilityHandle = AbilitySystem->GiveAbility(FGameplayAbilitySpec(LauncherData->FireAbilityClass, 1, INDEX_NONE, this));
}

void UNetProjectileLauncherComponent::HandleAbilitySystemUnlinked()
{
	// Mandatory: an ASC on the PlayerState survives respawn and would collect duplicates
	UAbilitySystemComponent* AbilitySystem = AbilityLink ? AbilityLink->GetAbilitySystem() : nullptr;
	if (AbilitySystem && GetOwner()->HasAuthority() && GrantedAbilityHandle.IsValid())
	{
		AbilitySystem->ClearAbility(GrantedAbilityHandle);
	}
	GrantedAbilityHandle = FGameplayAbilitySpecHandle();
}

void UNetProjectileLauncherComponent::RequestFire(FVector AimDirection)
{
	UAbilitySystemComponent* AbilitySystem = AbilityLink ? AbilityLink->GetAbilitySystem() : nullptr;
	if (!AbilitySystem || !AimDirection.Normalize())
	{
		return;
	}

	PendingAimDirection = AimDirection;

	// Found by source object, because on clients the granted handle is not stored
	for (const FGameplayAbilitySpec& AbilitySpec : AbilitySystem->GetActivatableAbilities())
	{
		if (AbilitySpec.SourceObject.Get() == this)
		{
			AbilitySystem->TryActivateAbility(AbilitySpec.Handle);
			return;
		}
	}
}

void UNetProjectileLauncherComponent::SetMuzzle(USceneComponent* NewMuzzleComponent, FName NewMuzzleSocketName)
{
	MuzzleComponent = NewMuzzleComponent;
	MuzzleSocketName = NewMuzzleSocketName;
}

FVector UNetProjectileLauncherComponent::GetMuzzleLocation() const
{
	const USceneComponent* SourceComponent = MuzzleComponent ? MuzzleComponent.Get() : GetOwner()->GetRootComponent();
	if (!SourceComponent)
	{
		return GetOwner()->GetActorLocation();
	}

	const FTransform MuzzleTransform = SourceComponent->GetSocketTransform(MuzzleSocketName);
	return MuzzleTransform.GetLocation() + MuzzleTransform.GetRotation().RotateVector(MuzzleOffset);
}

bool UNetProjectileLauncherComponent::AcceptClientShotId(uint16 ShotId)
{
	// The signed difference keeps working when the counter wraps around
	if (static_cast<int16>(ShotId - LastAcceptedShotId) <= 0)
	{
		return false;
	}

	LastAcceptedShotId = ShotId;
	return true;
}

ANetProjectile* UNetProjectileLauncherComponent::SpawnProjectile(const FVector& Origin, const FVector& Direction, uint16 ShotId, bool bCosmetic)
{
	UWorld* World = GetWorld();
	if (!World || !LauncherData || !LauncherData->ProjectileClass)
	{
		return nullptr;
	}

	const FTransform SpawnTransform(Direction.Rotation(), Origin);
	APawn* ShooterPawn = Cast<APawn>(GetOwner());
	ANetProjectile* Projectile = World->SpawnActorDeferred<ANetProjectile>(LauncherData->ProjectileClass, SpawnTransform, GetOwner(), ShooterPawn, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Projectile)
	{
		Projectile->SetupShot(LauncherData, ShotId, bCosmetic);
		Projectile->FinishSpawning(SpawnTransform);
	}
	return Projectile;
}

void UNetProjectileLauncherComponent::SpawnFakeProjectile(const FVector& Origin, const FVector& Direction, uint16 ShotId)
{
	if (ANetProjectile* FakeProjectile = SpawnProjectile(Origin, Direction, ShotId, true))
	{
		FakeProjectiles.Add(ShotId, FakeProjectile);
		// The counter wraps around: forget the answer to the old shot with this id
		ResolvedShots.Remove(ShotId);
	}
}

void UNetProjectileLauncherComponent::DiscardFakeProjectile(uint16 ShotId)
{
	TWeakObjectPtr<ANetProjectile> FakeProjectile;
	if (FakeProjectiles.RemoveAndCopyValue(ShotId, FakeProjectile) && FakeProjectile.IsValid())
	{
		FakeProjectile->Destroy();
	}
}

void UNetProjectileLauncherComponent::HandleShotRejected(uint16 ShotId)
{
	DiscardFakeProjectile(ShotId);

	TWeakObjectPtr<UNetCombatTargetComponent> PredictedTarget;
	if (PredictedTargets.RemoveAndCopyValue(ShotId, PredictedTarget) && PredictedTarget.IsValid())
	{
		PredictedTarget->CancelPredictedDamage(this, ShotId);
	}
	OnNetProjectileLauncherComponent_ShotRejected.Broadcast(ShotId);
}

void UNetProjectileLauncherComponent::NotifyShotFired(uint16 ShotId)
{
	OnNetProjectileLauncherComponent_ShotFired.Broadcast(ShotId);
}

void UNetProjectileLauncherComponent::ClientRejectShot_Implementation(uint16 ShotId)
{
	HandleShotRejected(ShotId);
}

void UNetProjectileLauncherComponent::PredictHit(uint16 ShotId, AActor* HitActor)
{
	UNetCombatTargetComponent* CombatTarget = HitActor ? HitActor->FindComponentByClass<UNetCombatTargetComponent>() : nullptr;
	if (!CombatTarget || HitActor->IsHidden() || !LauncherData || ResolvedShots.Contains(ShotId))
	{
		return;
	}

	const APawn* ShooterPawn = Cast<APawn>(GetOwner());
	const APlayerState* ShooterPlayerState = ShooterPawn ? ShooterPawn->GetPlayerState() : nullptr;
	const float PingSeconds = ShooterPlayerState ? ShooterPlayerState->GetPingInMilliseconds() * 0.001f : 0.f;

	PredictedTargets.Add(ShotId, CombatTarget);
	CombatTarget->AddPredictedDamage(this, ShotId, LauncherData->Damage, LauncherData->PredictionTimeoutSeconds + PingSeconds);
}

void UNetProjectileLauncherComponent::ClientResolveShot_Implementation(uint16 ShotId, AActor* HitActor)
{
	ResolvedShots.Add(ShotId);

	TWeakObjectPtr<UNetCombatTargetComponent> PredictedTarget;
	if (PredictedTargets.RemoveAndCopyValue(ShotId, PredictedTarget) && PredictedTarget.IsValid() && PredictedTarget->GetOwner() != HitActor)
	{
		// The server saw it differently: take the predicted damage back
		PredictedTarget->CancelPredictedDamage(this, ShotId);
	}
}
