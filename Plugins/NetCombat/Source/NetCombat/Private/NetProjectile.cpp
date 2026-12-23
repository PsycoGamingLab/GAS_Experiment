#include "NetProjectile.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "NetCombatTypes.h"
#include "NetProjectileLauncherComponent.h"
#include "NetProjectileLauncherData.h"

ANetProjectile::ANetProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(true);

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(15.f);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	SetRootComponent(CollisionSphere);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->ProjectileGravityScale = 0.f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->InitialSpeed = 3000.f;
	ProjectileMovement->MaxSpeed = 3000.f;
}

void ANetProjectile::SetupShot(const UNetProjectileLauncherData* NewLauncherData, uint16 NewShotId, bool bNewCosmetic)
{
	LauncherData = NewLauncherData;
	ShotId = NewShotId;
	bCosmetic = bNewCosmetic;

	if (bCosmetic)
	{
		SetReplicates(false);
	}

	if (LauncherData)
	{
		ProjectileMovement->InitialSpeed = LauncherData->ProjectileSpeed;
		ProjectileMovement->MaxSpeed = LauncherData->ProjectileSpeed;
		InitialLifeSpan = LauncherData->ProjectileLifeSeconds;
	}
}

void ANetProjectile::BeginPlay()
{
	Super::BeginPlay();

	APawn* ShooterPawn = GetInstigator();
	if (ShooterPawn)
	{
		CollisionSphere->IgnoreActorWhenMoving(ShooterPawn, true);
	}

	ProjectileMovement->OnProjectileStop.AddDynamic(this, &ANetProjectile::HandleProjectileStop);

	// The replicated projectile reached the shooting client: it replaces the predicted one
	if (!HasAuthority() && !bCosmetic && ShooterPawn && ShooterPawn->IsLocallyControlled())
	{
		if (UNetProjectileLauncherComponent* Launcher = ShooterPawn->FindComponentByClass<UNetProjectileLauncherComponent>())
		{
			Launcher->DiscardFakeProjectile(ShotId);
		}
	}
}

void ANetProjectile::AdvanceShot(float ForwardSeconds)
{
	if (ForwardSeconds <= 0.f || bHasImpacted)
	{
		return;
	}

	FHitResult ImpactResult;
	const FVector ForwardOffset = GetActorForwardVector() * ProjectileMovement->InitialSpeed * ForwardSeconds;
	AddActorWorldOffset(ForwardOffset, true, &ImpactResult);
	if (ImpactResult.bBlockingHit)
	{
		HandleImpact(ImpactResult);
	}
}

void ANetProjectile::HandleProjectileStop(const FHitResult& ImpactResult)
{
	HandleImpact(ImpactResult);
}

void ANetProjectile::HandleImpact(const FHitResult& ImpactResult)
{
	if (bHasImpacted)
	{
		return;
	}
	bHasImpacted = true;

	if (bCosmetic)
	{
		Destroy();
		return;
	}

	// Simulated copies only wait for the server to remove them
	if (!HasAuthority())
	{
		return;
	}

	UAbilitySystemComponent* TargetAbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(ImpactResult.GetActor());
	if (TargetAbilitySystem && LauncherData && LauncherData->DamageEffectClass)
	{
		FGameplayEffectContextHandle EffectContext = TargetAbilitySystem->MakeEffectContext();
		EffectContext.AddInstigator(GetInstigator(), this);
		EffectContext.AddHitResult(ImpactResult);

		const FGameplayEffectSpecHandle DamageSpec = TargetAbilitySystem->MakeOutgoingSpec(LauncherData->DamageEffectClass, 1.f, EffectContext);
		if (DamageSpec.IsValid())
		{
			DamageSpec.Data->SetSetByCallerMagnitude(NetCombatTags::Data_Damage, -LauncherData->Damage);
			TargetAbilitySystem->ApplyGameplayEffectSpecToSelf(*DamageSpec.Data.Get());
			UE_LOG(LogNetCombat, Log, TEXT("%s hit %s for %.0f damage"), *GetNameSafe(GetInstigator()), *GetNameSafe(ImpactResult.GetActor()), LauncherData->Damage);
		}
	}

	// Stay alive for a moment, so clients receive the projectile even if it hit right after spawning
	ProjectileMovement->StopMovementImmediately();
	SetActorEnableCollision(false);
	SetActorHiddenInGame(true);
	SetLifeSpan(0.2f);
}

void ANetProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ANetProjectile, ShotId, COND_OwnerOnly);
}
