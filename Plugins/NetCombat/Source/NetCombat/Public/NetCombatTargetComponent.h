#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NetCombatTargetComponent.generated.h"

class UNetProjectileLauncherComponent;

DECLARE_MULTICAST_DELEGATE(FOnNetCombatTargetPredictedDamageChanged);

/**
 * What makes a pawn a fair target online. Contract C-22.
 * Server: keeps a short history of where the pawn was, to judge shots as the shooter saw them.
 * Shooting client: holds the damage it predicted and the server has not confirmed yet (presentation only).
 */
UCLASS(ClassGroup = (NetCombat), meta = (BlueprintSpawnableComponent))
class NETCOMBAT_API UNetCombatTargetComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNetCombatTargetComponent();

	// Server: collision cylinder of the owner as it was RewindSeconds ago
	void GetRewoundCylinder(float RewindSeconds, FVector& OutCenter, float& OutRadius, float& OutHalfHeight) const;

	// Client prediction
	void AddPredictedDamage(const UNetProjectileLauncherComponent* Launcher, uint16 ShotId, float Damage, float TimeoutSeconds);
	void CancelPredictedDamage(const UNetProjectileLauncherComponent* Launcher, uint16 ShotId);
	// The replicated health went down: that much of the prediction is now real
	void ConfirmDamage(float ConfirmedDamage);
	float GetPredictedDamage() const;

	// EV-16
	FOnNetCombatTargetPredictedDamageChanged OnNetCombatTarget_PredictedDamageChanged;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// How far back the server can rewind
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Rewind", meta = (ClampMin = "0.05"))
	float HistorySeconds = 0.5f;

private:
	struct FPositionSample
	{
		float Time = 0.f;
		FVector Center = FVector::ZeroVector;
	};

	struct FPredictedHit
	{
		TWeakObjectPtr<const UNetProjectileLauncherComponent> Launcher;
		uint16 ShotId = 0;
		float Damage = 0.f;
		float ExpireTime = 0.f;
	};

	TArray<FPositionSample> History;
	TArray<FPredictedHit> PredictedHits;
	// Safety net for predictions the server never answers
	FTimerHandle ExpiryTimer;

	void ScheduleExpiry();
	void ExpirePredictions();
};
