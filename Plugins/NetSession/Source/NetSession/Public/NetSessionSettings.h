#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NetSessionSettings.generated.h"

/** C-13: Project Settings > Plugins > NetSession. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "NetSession"))
class NETSESSION_API UNetSessionSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Session", meta = (ClampMin = "2"))
	int32 MaxPlayers = 4;

	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Session", meta = (ClampMin = "1"))
	int32 MaxSearchResults = 100;

	/** Map opened as a listen server after hosting. Hosting fails while this is empty. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Maps")
	TSoftObjectPtr<UWorld> LobbyMap;

	/** Map opened after leaving a session. Empty uses the project default map. */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Maps")
	TSoftObjectPtr<UWorld> MenuMap;

	/** Searches keep only sessions with this value (AppID 480 is shared by many projects). */
	UPROPERTY(EditAnywhere, Config, BlueprintReadOnly, Category = "Session")
	FString ProjectSearchKey = TEXT("GASExp");
};
