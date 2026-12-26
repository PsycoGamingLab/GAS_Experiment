#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayAbilitySpecHandle.h"
#include "NetProjectileLauncherComponent.generated.h"

class ANetProjectile;
class UNetAbilityLinkComponent;
class UNetCombatTargetComponent;
class UNetProjectileLauncherData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNetProjectileShot, int32, ShotId);

/**
 * Add it to any actor that has a UNetAbilityLinkComponent to make it shoot. It grants the fire
 * ability, gives the muzzle transform and tracks the predicted projectiles. Contract C-17.
 */
UCLASS(ClassGroup = (NetCombat), meta = (BlueprintSpawnableComponent))
class NETCOMBAT_API UNetProjectileLauncherComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNetProjectileLauncherComponent();

	// The only entry point, for player input, AI or Blueprint. Does nothing while not linked
	UFUNCTION(BlueprintCallable, Category = "NetCombat|Launcher")
	void RequestFire(FVector AimDirection);

	UFUNCTION(BlueprintCallable, Category = "NetCombat|Launcher")
	void SetMuzzle(USceneComponent* NewMuzzleComponent, FName NewMuzzleSocketName);

	UPROPERTY(BlueprintAssignable, Category = "NetCombat|Launcher")
	FOnNetProjectileShot OnNetProjectileLauncherComponent_ShotFired;

	UPROPERTY(BlueprintAssignable, Category = "NetCombat|Launcher")
	FOnNetProjectileShot OnNetProjectileLauncherComponent_ShotRejected;

	// Used by the fire ability
	const UNetProjectileLauncherData* GetLauncherData() const { return LauncherData; }
	FVector GetMuzzleLocation() const;
	FVector GetPendingAimDirection() const { return PendingAimDirection; }
	uint16 TakeNextShotId() { return ++LastShotId; }

	// Server: accepts a client shot id only once and only in order
	bool AcceptClientShotId(uint16 ShotId);

	ANetProjectile* SpawnProjectile(const FVector& Origin, const FVector& Direction, uint16 ShotId, bool bCosmetic);
	void SpawnFakeProjectile(const FVector& Origin, const FVector& Direction, uint16 ShotId);
	void DiscardFakeProjectile(uint16 ShotId);
	void HandleShotRejected(uint16 ShotId);
	void NotifyShotFired(uint16 ShotId);

	// Shooting client: its predicted projectile touched something
	void PredictHit(uint16 ShotId, AActor* HitActor);

	UFUNCTION(Client, Reliable)
	void ClientRejectShot(uint16 ShotId);

	// What the server projectile really hit (null = nothing)
	UFUNCTION(Client, Reliable)
	void ClientResolveShot(uint16 ShotId, AActor* HitActor);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Launcher")
	TObjectPtr<UNetProjectileLauncherData> LauncherData;

	// Scene component of the owner where shots start. Empty means the owner root
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Muzzle")
	FName MuzzleComponentName;

	// Offset from the muzzle component or socket, in its rotation
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Muzzle")
	FVector MuzzleOffset = FVector::ZeroVector;

private:
	UPROPERTY(Transient)
	TObjectPtr<UNetAbilityLinkComponent> AbilityLink;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> MuzzleComponent;

	FName MuzzleSocketName;
	FGameplayAbilitySpecHandle GrantedAbilityHandle;
	FDelegateHandle LinkedHandle;
	FDelegateHandle UnlinkedHandle;
	TMap<uint16, TWeakObjectPtr<ANetProjectile>> FakeProjectiles;
	TMap<uint16, TWeakObjectPtr<UNetCombatTargetComponent>> PredictedTargets;
	// Shots the server already answered: predicting them now would count the damage twice
	TSet<uint16> ResolvedShots;
	FVector PendingAimDirection = FVector::ForwardVector;
	uint16 LastShotId = 0;
	uint16 LastAcceptedShotId = 0;

	void HandleAbilitySystemLinked();
	void HandleAbilitySystemUnlinked();
};
