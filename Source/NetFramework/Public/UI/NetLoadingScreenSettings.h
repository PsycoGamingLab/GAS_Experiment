#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NetLoadingScreenSettings.generated.h"

class UNetLoadingScreenWidget;

/** Project Settings > Game > Net Loading Screen. */
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "Net Loading Screen"))
class NETFRAMEWORK_API UNetLoadingScreenSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	// Shown while players travel together between maps. Empty: no loading screen
	UPROPERTY(EditAnywhere, config, Category = "Loading Screen")
	TSoftClassPtr<UNetLoadingScreenWidget> WidgetClass;
};
