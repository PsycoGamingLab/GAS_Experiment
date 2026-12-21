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
 * Un pezzo visivo del personaggio mostrato nel Preview Stage (corpo, testa, capelli, vestiti...).
 * Tutto soft: il PawnData resta leggero e gli asset vengono caricati solo quando servono.
 */
USTRUCT(BlueprintType)
struct NETFRAMEWORK_API FPawnPreviewPart
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Preview")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	// Opzionale: sovrascrive i materiali dello slot (indice = indice slot della mesh)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Preview")
	TArray<TSoftObjectPtr<UMaterialInterface>> MaterialOverrides;
};

/**
 * Data asset che descrive un pawn selezionabile.
 * Contiene SOLO riferimenti soft: caricare il PawnData (lobby, liste UI) non carica
 * il Blueprint del character ne' i suoi componenti.
 */
UCLASS( BlueprintType, Const, Meta = (DisplayName = "Pawn Data", ShortTooltip = "Data asset used to define a Pawn."))
class NETFRAMEWORK_API UPawnData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Classe del pawn da spawnare in gioco. SOFT: viene caricata solo dal server quando serve (spawn).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Pawn")
	TSoftClassPtr<APawn> PawnClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Pawn")
	FName PawnName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Pawn")
	UTexture2D* Portrait;

	// --- Preview (lobby) ---
	// Descrizione leggera del solo aspetto del personaggio, usata dal Preview Stage al posto della classe pawn.
	// Il primo elemento e' il pezzo "leader" (scheletro principale): gli altri seguono la sua animazione.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Preview")
	TArray<FPawnPreviewPart> PreviewParts;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Preview")
	TSoftObjectPtr<UAnimationAsset> IdleAnimation;

	// Tutti gli asset da caricare per mostrare la preview
	void GetPreviewAssetPaths(TArray<FSoftObjectPath>& OutPaths) const;


	// // Ability sets to grant to this pawn's ability system.
	// UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Abilities")
	// TArray<TObjectPtr<>> AbilitySets;
};
