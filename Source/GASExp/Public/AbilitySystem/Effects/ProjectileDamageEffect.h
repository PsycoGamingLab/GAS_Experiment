#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "ProjectileDamageEffect.generated.h"

/** Instant health change. The launcher passes the (negative) amount through Net.Combat.Data.Damage */
UCLASS()
class GASEXP_API UProjectileDamageEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UProjectileDamageEffect();
};
