// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PawnAppearanceComponent.generated.h"

class UPawnData;
class USkeletalMeshComponent;
struct FStreamableHandle;

/**
 * Applies the visual parts described by a UPawnData (PreviewParts) to the owning pawn.
 * Add it to every pawn Blueprint that can be spawned from a selectable PawnData.
 *
 * ANetworkPlayerState pushes the selected PawnData here on the server and on every client
 * (through OnPawnSet / OnRep_SelectedClass), so the spawned pawn matches the lobby preview.
 *
 * - The first part replaces the mesh of the leader component (ACharacter mesh).
 * - Other parts become extra skeletal mesh components that follow the leader pose.
 * - Skeletal mesh components of the pawn tagged with ReplaceablePartTag are emptied,
 *   so the default parts configured in the Blueprint do not stack with the new ones.
 * - A PawnData without parts leaves the Blueprint appearance untouched.
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class NETFRAMEWORK_API UPawnAppearanceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPawnAppearanceComponent();

	// Loads the parts of the given PawnData asynchronously and applies them. Calling it again with the same asset does nothing.
	UFUNCTION(BlueprintCallable, Category = "Networking|Appearance")
	void ApplyAppearance(const UPawnData* PawnData);

	// Component tag marking the pawn's own skeletal mesh components that are emptied when a PawnData provides its parts
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Networking|Appearance")
	FName ReplaceablePartTag = TEXT("AppearanceReplaceable");

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// Mesh whose skeleton drives the other parts: the ACharacter mesh, or the first skeletal mesh found
	USkeletalMeshComponent* ResolveLeaderMesh() const;

	void ApplyLoadedParts(const UPawnData* PawnData);
	void ClearExtraParts();

	// PawnData whose parts are loaded or applied
	UPROPERTY(Transient)
	TObjectPtr<const UPawnData> RequestedPawnData;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> ExtraPartComponents;

	// Non-UObject type: no UPROPERTY. Keeps the requested assets alive while they load and after.
	TSharedPtr<FStreamableHandle> PartsHandle;
};
