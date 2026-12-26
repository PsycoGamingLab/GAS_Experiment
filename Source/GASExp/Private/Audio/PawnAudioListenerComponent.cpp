#include "Audio/PawnAudioListenerComponent.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GASExp.h"

UPawnAudioListenerComponent::UPawnAudioListenerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UPawnAudioListenerComponent::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* ListeningPlayer = Cast<APlayerController>(GetOwner());
	if (!ListeningPlayer)
	{
		UE_LOG(LogGASExp, Error, TEXT("%s: the pawn audio listener must be on a PlayerController"), *GetNameSafe(GetOwner()));
		return;
	}

	ListeningPlayer->OnPossessedPawnChanged.AddUniqueDynamic(this, &UPawnAudioListenerComponent::HandlePossessedPawnChanged);
	if (APawn* CurrentPawn = ListeningPlayer->GetPawn())
	{
		HandlePossessedPawnChanged(nullptr, CurrentPawn);
	}
}

void UPawnAudioListenerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (APlayerController* ListeningPlayer = Cast<APlayerController>(GetOwner()))
	{
		ListeningPlayer->OnPossessedPawnChanged.RemoveDynamic(this, &UPawnAudioListenerComponent::HandlePossessedPawnChanged);
		ListeningPlayer->ClearAudioListenerAttenuationOverride();
	}

	Super::EndPlay(EndPlayReason);
}

void UPawnAudioListenerComponent::HandlePossessedPawnChanged(APawn* PreviousPawn, APawn* NewPawn)
{
	// Only the local player listens. A listen server also holds the controllers of the remote players
	APlayerController* ListeningPlayer = CastChecked<APlayerController>(GetOwner());
	if (!ListeningPlayer->IsLocalController())
	{
		return;
	}

	if (NewPawn)
	{
		ListeningPlayer->SetAudioListenerAttenuationOverride(NewPawn->GetRootComponent(), FVector::ZeroVector);
	}
	else if (PreviousPawn)
	{
		// Waiting to respawn: keep listening from where the pawn was
		ListeningPlayer->SetAudioListenerAttenuationOverride(nullptr, PreviousPawn->GetActorLocation());
	}
}
