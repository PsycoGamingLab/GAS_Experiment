// Fill out your copyright notice in the Description page of Project Settings.


#include "Lobby/PreviewStage.h"

#include "Camera/CameraComponent.h"
#include "Data/PawnData.h"
#include "Engine/AssetManager.h"


// Sets default values
APreviewStage::APreviewStage()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
	
	bReplicates = false;
	
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>("RootSceneComponent");
	
	SkeletalMeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>("SkeletalMeshComponent");
	SkeletalMeshComponent->SetupAttachment(Root);
	
	PreviewStageCameraComponent = CreateDefaultSubobject<UCameraComponent>("CameraComponent");
	PreviewStageCameraComponent->SetupAttachment(Root);
}

void APreviewStage::ShowPreview(class UPawnData* PawnData)
{
	if (PawnData == nullptr || PawnData->IdleAnimation == nullptr) return;
	
	CurrentPawnData = PawnData;
	
	UAssetManager::GetStreamableManager().RequestAsyncLoad(
		PawnData->IdleAnimation.ToSoftObjectPath(),
		FStreamableDelegate::CreateLambda([this, HandlePtr = MakeShared<TSharedPtr<FStreamableHandle>>(),PawnData]()
		{
			// Runs when loading finishes
			// Access loaded assets via GetLoadedAsset() / GetLoadedAssets()
			if (SkeletalMeshComponent == nullptr) return;
			if (PawnData == CurrentPawnData)
			{
				SkeletalMeshComponent->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				SkeletalMeshComponent->PlayAnimation(PawnData->IdleAnimation.Get(), true);
			}
		})
				
				
	);
}



