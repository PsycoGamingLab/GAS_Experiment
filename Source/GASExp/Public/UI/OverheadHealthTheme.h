#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "OverheadHealthTheme.generated.h"

/** Look of the overhead health bar. Every color and timing is edited in the asset */
UCLASS(BlueprintType)
class GASEXP_API UOverheadHealthTheme : public UDataAsset
{
	GENERATED_BODY()

public:
	// Indexed by team id
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Theme|Colors")
	TArray<FLinearColor> TeamColors;

	// Used while the team is unknown
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Theme|Colors")
	FLinearColor NeutralColor;

	// Trail showing the health just lost
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Theme|Colors")
	FLinearColor DamageTrailColor;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Theme|Animation", meta = (ClampMin = "0"))
	float TrailDelaySeconds = 0.35f;

	// Fraction of the whole bar drained per second
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Theme|Animation", meta = (ClampMin = "0.1"))
	float TrailDrainPerSecond = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Theme|Animation", meta = (ClampMin = "0.1"))
	float DamageTextSeconds = 0.9f;

	// How far the damage number rises while it fades
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Theme|Animation")
	float DamageTextRise = 28.f;
};
