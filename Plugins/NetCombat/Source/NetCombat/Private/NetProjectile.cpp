#include "NetProjectile.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SphereComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "NetCombatTargetComponent.h"
#include "NetCombatTypes.h"
#include "NetProjectileLauncherComponent.h"
#include "NetProjectileLauncherData.h"

ANetProjectile::ANetProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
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

		CreditedActor = ShooterPawn->GetPlayerState();
		if (!CreditedActor)
		{
			CreditedActor = ShooterPawn;
		}
	}

	ProjectileMovement->OnProjectileStop.AddDynamic(this, &ANetProjectile::HandleProjectileStop);

	// The shooting client already flies its predicted copy: the replicated one stays unseen,
	// otherwise the shot would jump back by the ping
	if (!HasAuthority() && !bCosmetic && ShooterPawn && ShooterPawn->IsLocallyControlled())
	{
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
	}

	TestedLocation = GetActorLocation();
	if (HasAuthority() && IsDecidingHits())
	{
		// Pawns are judged by TestPawnsUpTo, never by the movement sweep. Tick before moving
		IgnorePawnCollision();
		ProjectileMovement->AddTickPrerequisiteActor(this);
		SetActorTickEnabled(true);
	}
}

void ANetProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Path covered since the last test, then pawns that appeared meanwhile
	if (!bHasImpacted && !TestPawnsUpTo(GetActorLocation()))
	{
		IgnorePawnCollision();
	}
}

void ANetProjectile::IgnorePawnCollision()
{
	for (TActorIterator<APawn> PawnIterator(GetWorld()); PawnIterator; ++PawnIterator)
	{
		CollisionSphere->IgnoreActorWhenMoving(*PawnIterator, true);
	}
}

bool ANetProjectile::TestPawnsUpTo(const FVector& PathEnd)
{
	const FVector PathStart = TestedLocation;
	TestedLocation = PathEnd;

	APawn* HitPawn = nullptr;
	FVector HitAxisPoint = FVector::ZeroVector;
	float HitRadius = 0.f;
	float NearestDistanceSquared = TNumericLimits<float>::Max();
	for (TActorIterator<APawn> PawnIterator(GetWorld()); PawnIterator; ++PawnIterator)
	{
		APawn* Candidate = *PawnIterator;
		if (Candidate == GetInstigator() || !Candidate->GetActorEnableCollision())
		{
			continue;
		}

		FVector Center = Candidate->GetActorLocation();
		float Radius = 0.f;
		float HalfHeight = 0.f;
		if (const UNetCombatTargetComponent* CombatTarget = Candidate->FindComponentByClass<UNetCombatTargetComponent>())
		{
			CombatTarget->GetRewoundCylinder(RewindSeconds, Center, Radius, HalfHeight);
		}
		else
		{
			Candidate->GetSimpleCollisionCylinder(Radius, HalfHeight);
		}

		const FVector AxisOffset(0.f, 0.f, FMath::Max(HalfHeight - Radius, 0.f));
		FVector PointOnPath;
		FVector PointOnAxis;
		FMath::SegmentDistToSegmentSafe(PathStart, PathEnd, Center - AxisOffset, Center + AxisOffset, PointOnPath, PointOnAxis);
		if (FVector::DistSquared(PointOnPath, PointOnAxis) > FMath::Square(Radius + CollisionSphere->GetScaledSphereRadius()))
		{
			continue;
		}

		const float DistanceSquared = static_cast<float>(FVector::DistSquared(PathStart, PointOnPath));
		if (DistanceSquared < NearestDistanceSquared)
		{
			NearestDistanceSquared = DistanceSquared;
			HitPawn = Candidate;
			HitAxisPoint = PointOnAxis;
			HitRadius = Radius;
		}
	}

	if (!HitPawn)
	{
		return false;
	}

	// First contact along the shot: the point nearest to the axis would be inside the pawn
	const FVector ShotDirection = (PathEnd - PathStart).GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());
	const FVector StartToAxis = HitAxisPoint - PathStart;
	const double AlongShot = FVector::DotProduct(StartToAxis, ShotDirection);
	const double MissDistanceSquared = StartToAxis.SizeSquared() - FMath::Square(AlongShot);
	const double ContactDistance = HitRadius + CollisionSphere->GetScaledSphereRadius();
	const double BackOff = FMath::Sqrt(FMath::Max(FMath::Square(ContactDistance) - MissDistanceSquared, 0.0));
	const FVector ContactLocation = PathStart + ShotDirection * (AlongShot - BackOff);
	const FVector SurfaceNormal = (ContactLocation - HitAxisPoint).GetSafeNormal(UE_SMALL_NUMBER, -ShotDirection);

	FHitResult PawnHit(HitPawn, Cast<UPrimitiveComponent>(HitPawn->GetRootComponent()), ContactLocation, SurfaceNormal);
	PawnHit.ImpactPoint = HitAxisPoint + SurfaceNormal * HitRadius;
	PawnHit.bBlockingHit = true;
	HandleImpact(PawnHit);
	return true;
}

void ANetProjectile::LifeSpanExpired()
{
	if (!bHasImpacted && HasAuthority() && IsDecidingHits())
	{
		ReportResult(nullptr);
	}
	Super::LifeSpanExpired();
}

void ANetProjectile::ReportResult(AActor* HitActor) const
{
	const APawn* ShooterPawn = GetInstigator();
	UNetProjectileLauncherComponent* Launcher = ShooterPawn ? ShooterPawn->FindComponentByClass<UNetProjectileLauncherComponent>() : nullptr;
	// A local shooter predicts nothing
	if (Launcher && !ShooterPawn->IsLocallyControlled())
	{
		Launcher->ClientResolveShot(ShotId, HitActor);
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
	// Pawns in front of a wall come first
	if (!TestPawnsUpTo(GetActorLocation()) && ImpactResult.bBlockingHit)
	{
		HandleImpact(ImpactResult);
	}
}

void ANetProjectile::HandleProjectileStop(const FHitResult& ImpactResult)
{
	// Pawns crossed during the last movement step, before the wall
	if (HasAuthority() && IsDecidingHits() && TestPawnsUpTo(GetActorLocation()))
	{
		return;
	}
	HandleImpact(ImpactResult);
}

void ANetProjectile::HandleImpact(const FHitResult& ImpactResult)
{
	if (bHasImpacted)
	{
		return;
	}
	bHasImpacted = true;

	if (GetNetMode() != NM_DedicatedServer)
	{
		ReceiveImpact(ImpactResult);
	}

	if (bCosmetic)
	{
		const APawn* ShooterPawn = GetInstigator();
		if (UNetProjectileLauncherComponent* Launcher = ShooterPawn ? ShooterPawn->FindComponentByClass<UNetProjectileLauncherComponent>() : nullptr)
		{
			Launcher->PredictHit(ShotId, ImpactResult.GetActor());
		}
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
		EffectContext.AddInstigator(CreditedActor, this);
		EffectContext.AddHitResult(ImpactResult);

		const FGameplayEffectSpecHandle DamageSpec = TargetAbilitySystem->MakeOutgoingSpec(LauncherData->DamageEffectClass, 1.f, EffectContext);
		if (DamageSpec.IsValid())
		{
			DamageSpec.Data->SetSetByCallerMagnitude(NetCombatTags::Data_Damage, -LauncherData->Damage);
			TargetAbilitySystem->ApplyGameplayEffectSpecToSelf(*DamageSpec.Data.Get());
			UE_LOG(LogNetCombat, Log, TEXT("%s hit %s for %.0f damage"), *GetNameSafe(GetInstigator()), *GetNameSafe(ImpactResult.GetActor()), LauncherData->Damage);
		}
	}

	ReportResult(ImpactResult.GetActor());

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
