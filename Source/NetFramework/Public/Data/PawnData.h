// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "PawnData.generated.h"

class APawn;
class USkeletalMesh;
class UMaterialInterface;
class UAnimationAsset;
class UTexture2D;

/**
 * A visual piece of the character shown in the Preview Stage (body, head, hair, clothes...).
 * Everything is soft: the PawnData stays light and assets are loaded only when needed.
 */
USTRUCT(BlueprintType)
struct NETFRAMEWORK_API FPawnPreviewPart
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Preview")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	// Optional: overrides the slot materials (index = mesh material slot index)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Preview")
	TArray<TSoftObjectPtr<UMaterialInterface>> MaterialOverrides;
};

/**
 * Data asset describing a selectable pawn.
 * The pawn references are soft: loading the PawnData (lobby, UI lists) does not load
 * the character Blueprint or its components.
 */
UCLASS( BlueprintType, Const, Meta = (DisplayName = "Pawn Data", ShortTooltip = "Data asset used to define a Pawn."))
class NETFRAMEWORK_API UPawnData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Pawn class to spawn in game. SOFT: loaded only by the server when needed (spawn).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Pawn")
	TSoftClassPtr<APawn> PawnClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Pawn")
	FText PawnName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Pawn")
	UTexture2D* Portrait;

	// --- Preview (lobby) ---
	// Light description of the character appearance only, used by the Preview Stage instead of the pawn class.
	// The first element is the "leader" piece (main skeleton): the others follow its animation.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Preview")
	TArray<FPawnPreviewPart> PreviewParts;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Preview")
	TSoftObjectPtr<UAnimationAsset> IdleAnimation;

	// All the assets to load to show the preview
	void GetPreviewAssetPaths(TArray<FSoftObjectPath>& OutPaths) const;


	// // Ability sets to grant to this pawn's ability system.
	// UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Abilities")
	// TArray<TObjectPtr<>> AbilitySets;
};
