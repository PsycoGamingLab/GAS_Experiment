#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Kismet/KismetMathLibrary.h"
#include "PawnLifeEffectsData.generated.h"

class UNiagaraSystem;

USTRUCT(BlueprintType)
struct FPawnScaleKey
{
	GENERATED_BODY()

	// Seconds from the start of the effect
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Life Effects", meta = (ClampMin = "0"))
	float Time = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Life Effects", meta = (ClampMin = "0"))
	FVector Scale = FVector::OneVector;

	// How the scale travels from the previous key to this one
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Life Effects")
	TEnumAsByte<EEasingFunc::Type> Easing = EEasingFunc::Linear;
};

USTRUCT(BlueprintType)
struct FPawnLifeEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Life Effects")
	TSoftObjectPtr<UNiagaraSystem> Effect;

	// Seconds between the start of the scale animation and the particles
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Life Effects", meta = (ClampMin = "0"))
	float EffectDelay = 0.f;

	// Height of the particles above the scaled component
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Life Effects")
	float EffectHeight = 0.f;

	// In time order. Empty: the scale does not change
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Life Effects")
	TArray<FPawnScaleKey> ScaleKeys;

	FVector GetScaleAt(float Seconds) const;
	float GetDuration() const;
};

/** How a pawn appears when it spawns and vanishes when it dies. Used by UPawnLifeEffectsComponent. */
UCLASS(BlueprintType)
class GASEXP_API UPawnLifeEffectsData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Life Effects")
	FPawnLifeEffect Appear;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Life Effects")
	FPawnLifeEffect Vanish;
};
