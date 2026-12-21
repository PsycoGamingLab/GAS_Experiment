// Fill out your copyright notice in the Description page of Project Settings.


#include "Lobby/PreviewStage.h"

#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimationAsset.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Data/PawnData.h"
#include "Engine/AssetManager.h"


// Sets default values
APreviewStage::APreviewStage()
{
	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;
	
	bReplicates = false;
	
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>("RootSceneComponent");
	SetRootComponent(Root);

	SkeletalMeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>("SkeletalMeshComponent");
	SkeletalMeshComponent->SetupAttachment(Root);
	
	PreviewStageCameraComponent = CreateDefaultSubobject<UCameraComponent>("CameraComponent");
	PreviewStageCameraComponent->SetupAttachment(Root);
	PreviewStageCameraComponent->SetRelativeLocation(FVector(-350.f, 0.f, 130.f));
	PreviewStageCameraComponent->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));

	// Lo stage usa il lighting channel 1: le luci dello stage non toccano il resto del livello
	// e il personaggio non e' influenzato dalle luci della lobby.
	FLightingChannels StageChannels;
	StageChannels.bChannel0 = false;
	StageChannels.bChannel1 = true;
	SkeletalMeshComponent->LightingChannels = StageChannels;

	KeyLight = CreateDefaultSubobject<USpotLightComponent>("KeyLight");
	KeyLight->SetupAttachment(Root);
	KeyLight->SetRelativeLocation(FVector(-250.f, -120.f, 320.f));
	KeyLight->SetRelativeRotation(FRotator(-55.f, 20.f, 0.f));
	KeyLight->SetIntensity(8000.f);
	KeyLight->SetAttenuationRadius(900.f);
	KeyLight->SetOuterConeAngle(35.f);
	KeyLight->SetInnerConeAngle(15.f);
	KeyLight->SetLightColor(FLinearColor(1.f, 0.92f, 0.8f));
	KeyLight->SetVolumetricScatteringIntensity(2.f);
	KeyLight->SetCastShadows(false);
	KeyLight->LightingChannels = StageChannels;

	RimLight = CreateDefaultSubobject<USpotLightComponent>("RimLight");
	RimLight->SetupAttachment(Root);
	RimLight->SetRelativeLocation(FVector(250.f, 100.f, 250.f));
	RimLight->SetRelativeRotation(FRotator(-40.f, 160.f, 0.f));
	RimLight->SetIntensity(12000.f);
	RimLight->SetAttenuationRadius(900.f);
	RimLight->SetOuterConeAngle(40.f);
	RimLight->SetInnerConeAngle(10.f);
	RimLight->SetLightColor(FLinearColor(0.6f, 0.75f, 1.f));
	RimLight->SetVolumetricScatteringIntensity(4.f);
	RimLight->SetCastShadows(false);
	RimLight->LightingChannels = StageChannels;

	FillLight = CreateDefaultSubobject<UPointLightComponent>("FillLight");
	FillLight->SetupAttachment(Root);
	FillLight->SetRelativeLocation(FVector(-200.f, 150.f, 80.f));
	FillLight->SetIntensity(800.f);
	FillLight->SetAttenuationRadius(500.f);
	FillLight->SetLightColor(FLinearColor(0.7f, 0.8f, 1.f));
	FillLight->SetCastShadows(false);
	FillLight->LightingChannels = StageChannels;

	FogSphere = CreateDefaultSubobject<UStaticMeshComponent>("FogSphere");
	FogSphere->SetupAttachment(Root);
	FogSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FogSphere->SetCastShadow(false);
	FogSphere->SetRelativeScale3D(FVector(-15.f, 15.f, 15.f)); // scala negativa = normali invertite, si vede dall'interno
	FogSphere->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		FogSphere->SetStaticMesh(SphereMesh.Object);
	}
}

void APreviewStage::BeginPlay()
{
	Super::BeginPlay();

	// Il BP salva il canale 0 sulla mesh: forziamo il canale dello stage a runtime
	FLightingChannels StageChannels;
	StageChannels.bChannel0 = false;
	StageChannels.bChannel1 = true;
	SkeletalMeshComponent->SetLightingChannels(StageChannels.bChannel0, StageChannels.bChannel1, StageChannels.bChannel2);

	if (FogSphereMaterial)
	{
		FogSphere->SetMaterial(0, FogSphereMaterial);
		FogSphere->SetVisibility(true);
	}
}

void APreviewStage::StartShowPreview()
{
	ShowPreview(StartPawnData);
}

void APreviewStage::ShowPreview(UPawnData* PawnData)
{
	if (PawnData == nullptr) return;

	CurrentPawnData = PawnData;

	// Cancella la richiesta precedente se l'utente cambia personaggio velocemente
	if (PreviewHandle.IsValid()) { PreviewHandle->CancelHandle(); }

	TArray<FSoftObjectPath> Paths;
	PawnData->GetPreviewAssetPaths(Paths);
	if (Paths.IsEmpty()) return;

	// Si caricano solo mesh, materiali e idle: mai la classe del pawn
	PreviewHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
		Paths,
		FStreamableDelegate::CreateWeakLambda(this, [this, WeakData = TWeakObjectPtr<UPawnData>(PawnData)]()
		{
			const UPawnData* Data = WeakData.Get();
			if (!Data || Data != CurrentPawnData) return;
			ApplyPreview(Data);
		}));
}

void APreviewStage::ClearExtraParts()
{
	for (USkeletalMeshComponent* Comp : ExtraPartComponents)
	{
		if (Comp) { Comp->DestroyComponent(); }
	}
	ExtraPartComponents.Reset();
}

void APreviewStage::ApplyPreview(const UPawnData* Data)
{
	if (!SkeletalMeshComponent) return;

	ClearExtraParts();

	auto ApplyMaterials = [](USkeletalMeshComponent* Comp, const FPawnPreviewPart& Part)
	{
		for (int32 i = 0; i < Part.MaterialOverrides.Num(); ++i)
		{
			if (UMaterialInterface* Mat = Part.MaterialOverrides[i].Get())
			{
				Comp->SetMaterial(i, Mat);
			}
		}
	};

	for (int32 i = 0; i < Data->PreviewParts.Num(); ++i)
	{
		const FPawnPreviewPart& Part = Data->PreviewParts[i];
		USkeletalMesh* Mesh = Part.Mesh.Get();
		if (!Mesh) continue;

		if (i == 0)
		{
			// Il primo pezzo e' il leader (scheletro principale)
			SkeletalMeshComponent->SetSkeletalMesh(Mesh);
			ApplyMaterials(SkeletalMeshComponent, Part);
			continue;
		}

		USkeletalMeshComponent* Extra = NewObject<USkeletalMeshComponent>(this);
		Extra->SetupAttachment(SkeletalMeshComponent);
		Extra->SetSkeletalMesh(Mesh);
		Extra->SetLightingChannels(false, true, false);
		Extra->RegisterComponent();
		Extra->SetLeaderPoseComponent(SkeletalMeshComponent);
		ApplyMaterials(Extra, Part);
		ExtraPartComponents.Add(Extra);
	}

	if (UAnimationAsset* Anim = Data->IdleAnimation.Get())
	{
		SkeletalMeshComponent->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		SkeletalMeshComponent->PlayAnimation(Anim, true);
	}
}
