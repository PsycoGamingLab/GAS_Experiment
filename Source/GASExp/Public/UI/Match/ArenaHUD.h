#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ArenaHUD.generated.h"

class UMatchHudWidget;

/** HUD of the arena maps: creates the match widget for its local player. */
UCLASS()
class GASEXP_API AArenaHUD : public AHUD
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arena|UI")
	TSubclassOf<UMatchHudWidget> MatchHudClass;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMatchHudWidget> MatchHud;
};
