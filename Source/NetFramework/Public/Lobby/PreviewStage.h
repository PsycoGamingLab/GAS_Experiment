// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Data/PawnData.h"
#include "GameFramework/Actor.h"
#include "PreviewStage.generated.h"

struct FStreamableHandle;
class UCameraComponent;

UCLASS()
class NETFRAMEWORK_API APreviewStage : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	APreviewStage();
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PreviewStage")
	UPawnData* StartPawnData;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PreviewStage")
	USkeletalMeshComponent* SkeletalMeshComponent;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PreviewStage")
	UCameraComponent* PreviewStageCameraComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PreviewStage|Lighting")
	TObjectPtr<class USpotLightComponent> KeyLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PreviewStage|Lighting")
	TObjectPtr<class USpotLightComponent> RimLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PreviewStage|Lighting")
	TObjectPtr<class UPointLightComponent> FillLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PreviewStage|Fog")
	TObjectPtr<class UStaticMeshComponent> FogSphere;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PreviewStage|Fog")
	TObjectPtr<class UMaterialInterface> FogSphereMaterial;

	virtual void BeginPlay() override;

	UFUNCTION(BLueprintCallable, Category = "PreviewStage")
	void ShowPreview(class UPawnData* PawnData);
	
	UFUNCTION(BLueprintCallable, Category = "PreviewStage")
	void StartShowPreview();
	
	UFUNCTION(BLueprintCallable, Category = "PreviewStage")
	UPawnData* GetSelectedClass(){return CurrentPawnData;}
	
private:
	UPROPERTY()
	UPawnData* CurrentPawnData;
	
	// Additional character parts in the preview (the first part uses SkeletalMeshComponent)
	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> ExtraPartComponents;

	void ApplyPreview(const UPawnData* Data);
	void ClearExtraParts();

	// Non-UObject type: no UPROPERTY. Keeps the current preview assets alive.
	TSharedPtr<struct FStreamableHandle> PreviewHandle;

};
