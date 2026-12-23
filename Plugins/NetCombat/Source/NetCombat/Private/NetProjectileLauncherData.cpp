#include "NetProjectileLauncherData.h"

#include "NetGameplayAbility_FireProjectile.h"
#include "NetProjectile.h"

UNetProjectileLauncherData::UNetProjectileLauncherData()
{
	ProjectileClass = ANetProjectile::StaticClass();
	FireAbilityClass = UNetGameplayAbility_FireProjectile::StaticClass();
}
