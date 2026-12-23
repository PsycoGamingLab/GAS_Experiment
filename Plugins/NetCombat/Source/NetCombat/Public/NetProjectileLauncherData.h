#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NetProjectileLauncherData.generated.h"

class ANetProjectile;
class UGameplayEffect;
class UNetGameplayAbility_FireProjectile;

/** Tuning of one launcher. Contract C-20. */
UCLASS(BlueprintType)
class NETCOMBAT_API UNetProjectileLauncherData : public UDataAsset
{
	GENERATED_BODY()

public:
	UNetProjectileLauncherData();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Classes")
	TSubclassOf<ANetProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Classes")
	TSubclassOf<UNetGameplayAbility_FireProjectile> FireAbilityClass;

	// Instant effect with a SetByCaller magnitude tagged Net.Combat.Data.Damage (receives a negative value)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Damage", meta = (ClampMin = "0"))
	float Damage = 25.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Shot", meta = (ClampMin = "0.05"))
	float CooldownSeconds = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Shot", meta = (ClampMin = "1"))
	float ProjectileSpeed = 3000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Shot", meta = (ClampMin = "0.1"))
	float ProjectileLifeSeconds = 5.f;

	// Largest accepted distance between the client muzzle and the server muzzle
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Network", meta = (ClampMin = "0"))
	float MaxOriginError = 200.f;

	// Cap of the server catch-up advance (half of the shooter ping)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetCombat|Network", meta = (ClampMin = "0"))
	float MaxForwardSeconds = 0.15f;
};
