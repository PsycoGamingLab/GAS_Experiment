#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

/** Player facing texts shared by the session screens. */
namespace NetSessionUIText
{
	FText GetFailureText(FGameplayTag Error);
}
