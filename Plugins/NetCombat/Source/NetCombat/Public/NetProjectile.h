#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NetProjectile.generated.h"

class UNetProjectileLauncherData;
class UProjectileMovementComponent;
class USphereComponent;

/**
 * Projectile. The server copy is replicated and decides the hit; the copy spawned by the
 * shooting client is cosmetic. Contract C-19.
 */
UCLASS(Blueprintable)
class NETCOMBAT_API ANetProjectile : public AActor
{
	GENERATED_BODY()

public:
	ANetProjectile();

	// Call between SpawnActorDeferred and FinishSpawning
	void SetupShot(const UNetProjectileLauncherData* NewLauncherData, uint16 NewShotId, bool bNewCosmetic);

	// Server catch-up: sweeps forward so nothing is skipped
	void AdvanceShot(float ForwardSeconds);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NetCombat|Projectile")
	TObjectPtr<USphereComponent> CollisionSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NetCombat|Projectile")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

private:
	UPROPERTY(Replicated)
	uint16 ShotId = 0;

	// Set on the server and on the cosmetic copy only
	UPROPERTY(Transient)
	TObjectPtr<const UNetProjectileLauncherData> LauncherData;

	bool bCosmetic = false;
	bool bHasImpacted = false;

	UFUNCTION()
	void HandleProjectileStop(const FHitResult& ImpactResult);

	void HandleImpact(const FHitResult& ImpactResult);
};
