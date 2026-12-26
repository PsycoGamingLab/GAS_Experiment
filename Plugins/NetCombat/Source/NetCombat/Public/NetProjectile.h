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

	// Server rollback: pawns are tested where they were this many seconds ago
	void SetRewindSeconds(float NewRewindSeconds) { RewindSeconds = NewRewindSeconds; }

	// Server catch-up: sweeps forward so nothing is skipped
	void AdvanceShot(float ForwardSeconds);

	virtual void Tick(float DeltaSeconds) override;
	virtual void LifeSpanExpired() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	// Cosmetic only, for effects and sounds: runs once on each machine that sees this copy hit something.
	// On the shooting client it is a prediction the server may not confirm. EV-17
	UFUNCTION(BlueprintImplementableEvent, Category = "NetCombat|Projectile", meta = (DisplayName = "On Impact"))
	void ReceiveImpact(const FHitResult& ImpactResult);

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

	// Used by the server: keeps the credit of the shot when the shooter's pawn is gone before the hit
	UPROPERTY(Transient)
	TObjectPtr<AActor> CreditedActor;

	bool bCosmetic = false;
	bool bHasImpacted = false;
	float RewindSeconds = 0.f;
	// End of the path already tested against pawns
	FVector TestedLocation = FVector::ZeroVector;

	// Server copy only: it decides the hits
	bool IsDecidingHits() const { return !bCosmetic && LauncherData != nullptr; }
	void IgnorePawnCollision();
	bool TestPawnsUpTo(const FVector& PathEnd);
	void ReportResult(AActor* HitActor) const;

	UFUNCTION()
	void HandleProjectileStop(const FHitResult& ImpactResult);

	void HandleImpact(const FHitResult& ImpactResult);
};
