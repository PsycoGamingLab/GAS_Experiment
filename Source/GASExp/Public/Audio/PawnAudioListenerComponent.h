#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PawnAudioListenerComponent.generated.h"

/**
 * Add it to a PlayerController with a distant camera. Sounds get quieter with the distance from the
 * controlled pawn, whatever its class, instead of the distance from the camera. Left and right still follow the camera.
 */
UCLASS(ClassGroup = (Audio), meta = (BlueprintSpawnableComponent))
class GASEXP_API UPawnAudioListenerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPawnAudioListenerComponent();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandlePossessedPawnChanged(APawn* PreviousPawn, APawn* NewPawn);
};
