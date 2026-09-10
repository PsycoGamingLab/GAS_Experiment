// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NetFrameworkModuleSettings.generated.h"

/**
 * 
 */
// NetFrameworkSettings.h — UDeveloperSettings, visibile in Project Settings > Plugins > NetFramework
UCLASS(config = EditorPerProjectUserSettings, defaultconfig, meta = (DisplayName = "NetFramework"))
class NETFRAMEWORK_API UNetFrameworkSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, config, Category = "PIE")
	bool bAutoEnableSeamlessTravelInEditor = true;
};