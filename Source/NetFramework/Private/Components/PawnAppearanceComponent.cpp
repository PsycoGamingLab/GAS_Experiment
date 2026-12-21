// Fill out your copyright notice in the Description page of Project Settings.


#include "Components/PawnAppearanceComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Data/PawnData.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInterface.h"
#include "Player/NetworkPlayerState.h"

DEFINE_LOG_CATEGORY_STATIC(LogPawnAppearance, Log, All);

UPawnAppearanceComponent::UPawnAppearanceComponent()
{
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bCanEverTick = false;
}

void UPawnAppearanceComponent::BeginPlay()
{
	Super::BeginPlay();

	// The PlayerState may already hold the selection when this component starts: apply it right away.
	// If not, ANetworkPlayerState pushes it later through OnPawnSet / OnRep_SelectedClass.
	if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (const ANetworkPlayerState* OwnerPlayerState = OwnerPawn->GetPlayerState<ANetworkPlayerState>())
		{
			if (const UPawnData* SelectedPawnData = OwnerPlayerState->GetSelectedClass())
			{
				ApplyAppearance(SelectedPawnData);
			}
		}
	}
}

void UPawnAppearanceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PartsHandle.IsValid())
	{
		PartsHandle->CancelHandle();
		PartsHandle.Reset();
	}
	ClearExtraParts();

	Super::EndPlay(EndPlayReason);
}

USkeletalMeshComponent* UPawnAppearanceComponent::ResolveLeaderMesh() const
{
	const AActor* OwnerActor = GetOwner();
	if (!OwnerActor) return nullptr;

	if (const ACharacter* OwnerCharacter = Cast<ACharacter>(OwnerActor))
	{
		return OwnerCharacter->GetMesh();
	}
	return OwnerActor->FindComponentByClass<USkeletalMeshComponent>();
}

void UPawnAppearanceComponent::ApplyAppearance(const UPawnData* PawnData)
{
	if (!IsValid(PawnData) || PawnData == RequestedPawnData) return;

	// A dedicated server renders nothing: skip the mesh loading cost
	if (GetNetMode() == NM_DedicatedServer) return;

	// This PawnData has no parts: keep the appearance configured in the pawn Blueprint
	TArray<FSoftObjectPath> PartPaths;
	PawnData->GetPreviewAssetPaths(PartPaths);
	if (PawnData->PreviewParts.IsEmpty() || PartPaths.IsEmpty()) return;

	RequestedPawnData = PawnData;

	// The player changed selection while a previous request was still loading
	if (PartsHandle.IsValid()) { PartsHandle->CancelHandle(); }

	PartsHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
		PartPaths,
		FStreamableDelegate::CreateWeakLambda(this, [this, WeakPawnData = TWeakObjectPtr<const UPawnData>(PawnData)]()
		{
			const UPawnData* LoadedPawnData = WeakPawnData.Get();
			// Ignore stale requests: only the latest requested PawnData is applied
			if (!LoadedPawnData || LoadedPawnData != RequestedPawnData) return;
			ApplyLoadedParts(LoadedPawnData);
		}));
}

void UPawnAppearanceComponent::ClearExtraParts()
{
	for (USkeletalMeshComponent* ExtraPart : ExtraPartComponents)
	{
		if (IsValid(ExtraPart)) { ExtraPart->DestroyComponent(); }
	}
	ExtraPartComponents.Reset();
}

void UPawnAppearanceComponent::ApplyLoadedParts(const UPawnData* PawnData)
{
	AActor* OwnerActor = GetOwner();
	USkeletalMeshComponent* LeaderMesh = ResolveLeaderMesh();
	if (!IsValid(OwnerActor) || !IsValid(LeaderMesh))
	{
		UE_LOG(LogPawnAppearance, Warning, TEXT("No leader skeletal mesh found on %s: appearance not applied"), *GetNameSafe(OwnerActor));
		return;
	}

	ClearExtraParts();

	// Empty the default parts configured in the Blueprint so they do not stack with the new ones
	TArray<USkeletalMeshComponent*> OwnerMeshes;
	OwnerActor->GetComponents<USkeletalMeshComponent>(OwnerMeshes);
	for (USkeletalMeshComponent* OwnerMesh : OwnerMeshes)
	{
		if (OwnerMesh != LeaderMesh && OwnerMesh->ComponentHasTag(ReplaceablePartTag))
		{
			OwnerMesh->SetSkeletalMesh(nullptr);
		}
	}

	auto ApplyMaterials = [](USkeletalMeshComponent* TargetMesh, const FPawnPreviewPart& Part)
	{
		for (int32 MaterialIndex = 0; MaterialIndex < Part.MaterialOverrides.Num(); ++MaterialIndex)
		{
			if (UMaterialInterface* OverrideMaterial = Part.MaterialOverrides[MaterialIndex].Get())
			{
				TargetMesh->SetMaterial(MaterialIndex, OverrideMaterial);
			}
		}
	};

	for (int32 PartIndex = 0; PartIndex < PawnData->PreviewParts.Num(); ++PartIndex)
	{
		const FPawnPreviewPart& Part = PawnData->PreviewParts[PartIndex];
		USkeletalMesh* PartMesh = Part.Mesh.Get();
		if (!PartMesh) continue;

		if (PartIndex == 0)
		{
			// The first part is the leader (main skeleton)
			LeaderMesh->SetSkeletalMesh(PartMesh);
			ApplyMaterials(LeaderMesh, Part);
			continue;
		}

		USkeletalMeshComponent* ExtraPart = NewObject<USkeletalMeshComponent>(OwnerActor);
		ExtraPart->SetupAttachment(LeaderMesh);
		ExtraPart->SetSkeletalMesh(PartMesh);
		ExtraPart->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ExtraPart->RegisterComponent();
		ExtraPart->SetLeaderPoseComponent(LeaderMesh);
		ApplyMaterials(ExtraPart, Part);
		ExtraPartComponents.Add(ExtraPart);
	}
}
