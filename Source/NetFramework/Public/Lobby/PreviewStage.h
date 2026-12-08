// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PreviewStage.generated.h"

class UCameraComponent;

UCLASS()
class NETFRAMEWORK_API APreviewStage : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	APreviewStage();
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PreviewStage")
	USkeletalMeshComponent* SkeletalMeshComponent;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PreviewStage")
	UCameraComponent* PreviewStageCameraComponent;

	/** Luce principale (spot dall'alto-fronte) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PreviewStage|Lighting")
	TObjectPtr<class USpotLightComponent> KeyLight;

	/** Luce di taglio da dietro, crea il contorno luminoso nella nebbia */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PreviewStage|Lighting")
	TObjectPtr<class USpotLightComponent> RimLight;

	/** Luce morbida di riempimento */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PreviewStage|Lighting")
	TObjectPtr<class UPointLightComponent> FillLight;

	/** Sfera invertita attorno al personaggio. Assegna in BP un materiale nebbia/gradiente (Unlit/Translucent). Nascosta finche' non ha un materiale. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PreviewStage|Fog")
	TObjectPtr<class UStaticMeshComponent> FogSphere;

	/** Materiale della sfera di nebbia (impostabile nel BP) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "PreviewStage|Fog")
	TObjectPtr<class UMaterialInterface> FogSphereMaterial;

	virtual void BeginPlay() override;

	UFUNCTION()
	void ShowPreview(class UPawnData* PawnData);
	
private:
	UPROPERTY()
	UPawnData* CurrentPawnData;
	

};
