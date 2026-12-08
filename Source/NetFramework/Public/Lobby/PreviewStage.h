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

	UFUNCTION()
	void ShowPreview(class UPawnData* PawnData);
	
private:
	UPROPERTY()
	UPawnData* CurrentPawnData;
	

};
