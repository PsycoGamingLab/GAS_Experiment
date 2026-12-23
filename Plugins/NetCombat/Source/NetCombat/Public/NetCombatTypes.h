#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Engine/NetSerialization.h"
#include "NativeGameplayTags.h"
#include "NetCombatTypes.generated.h"

NETCOMBAT_API DECLARE_LOG_CATEGORY_EXTERN(LogNetCombat, Log, All);

namespace NetCombatTags
{
	NETCOMBAT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Fire);
	NETCOMBAT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_CannotFire);
	NETCOMBAT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);
	NETCOMBAT_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_CooldownDuration);
}

// What the shooting client tells the server about one shot
USTRUCT()
struct NETCOMBAT_API FNetShotTargetData : public FGameplayAbilityTargetData
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize Origin;

	UPROPERTY()
	FVector_NetQuantizeNormal Direction;

	UPROPERTY()
	uint16 ShotId = 0;

	virtual UScriptStruct* GetScriptStruct() const override { return FNetShotTargetData::StaticStruct(); }

	bool NetSerialize(FArchive& Archive, UPackageMap* PackageMap, bool& bOutSuccess)
	{
		bool bOriginSerialized = true;
		bool bDirectionSerialized = true;
		Origin.NetSerialize(Archive, PackageMap, bOriginSerialized);
		Direction.NetSerialize(Archive, PackageMap, bDirectionSerialized);
		Archive << ShotId;
		bOutSuccess = bOriginSerialized && bDirectionSerialized;
		return true;
	}
};

template<>
struct TStructOpsTypeTraits<FNetShotTargetData> : public TStructOpsTypeTraitsBase2<FNetShotTargetData>
{
	enum
	{
		WithNetSerializer = true
	};
};
