#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "NetMainMenuPlayerController.generated.h"

class UNetMainMenuWidget;

/** Local owner of the main menu: shows the menu screen and looks through the menu camera. */
UCLASS()
class NETFRAMEWORK_API ANetMainMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ANetMainMenuPlayerController();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "NetFramework|UI|MainMenu")
	TSubclassOf<UNetMainMenuWidget> MainMenuClass;

	/** Actor tag of the camera placed in the menu map. */
	UPROPERTY(EditDefaultsOnly, Category = "NetFramework|UI|MainMenu")
	FName MenuCameraTag = TEXT("MenuCamera");

private:
	UPROPERTY(Transient)
	TObjectPtr<UNetMainMenuWidget> MainMenuWidget;
};
