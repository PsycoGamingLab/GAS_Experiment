#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NetLoadingScreenSubsystem.generated.h"

class AController;
class AGameStateBase;
class APawn;
class SWidget;
class UNetLoadingScreenWidget;
class UTeamMatchComponent;
struct FWorldContext;

/**
 * Covers the screen from the start of a seamless travel until the new map can be shown.
 * With match rules: until everyone has arrived, the match has prepared and the local pawn is there.
 * Without them: until the GameState exists. Local only, and it works with any pawn class.
 */
UCLASS()
class NETFRAMEWORK_API UNetLoadingScreenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	void HandleSeamlessTravelStarted(UWorld* CurrentWorld, const FString& LevelName);
	void HandleHardTravelStarted(const FWorldContext& WorldContext, const FString& MapName);
	void HandleMapLoaded(UWorld* LoadedWorld);
	void HandleGameStateSet(AGameStateBase* NewGameState);
	void HandleMatchInitialized();
	void HandleMatchPhaseChanged(FGameplayTag OldPhase, FGameplayTag NewPhase);

	UFUNCTION()
	void HandlePawnControllerChanged(APawn* ChangedPawn, AController* NewController);

	void ShowLoadingScreen();
	void HideIfReady();
	void HideLoadingScreen();
	void RemoveLoadingScreen();
	void StopWatchingMap();
	bool HasLocalPawn() const;

	UPROPERTY(Transient)
	TObjectPtr<UNetLoadingScreenWidget> LoadingWidget;

	// Added to the viewport directly: a widget added the usual way is removed together with its world
	TSharedPtr<SWidget> LoadingContent;

	TWeakObjectPtr<UWorld> WatchedWorld;
	TWeakObjectPtr<UTeamMatchComponent> WatchedMatch;
	bool bWaitingForMap = false;
	bool bLocalPawnArrived = false;
};
