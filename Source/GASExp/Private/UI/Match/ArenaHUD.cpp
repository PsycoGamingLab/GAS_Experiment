#include "UI/Match/ArenaHUD.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "UI/Match/MatchHudWidget.h"

void AArenaHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* LocalPlayerOwner = GetOwningPlayerController();
	if (MatchHudClass && LocalPlayerOwner && LocalPlayerOwner->IsLocalController())
	{
		MatchHud = CreateWidget<UMatchHudWidget>(LocalPlayerOwner, MatchHudClass);
		MatchHud->AddToViewport();
	}
}

void AArenaHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (MatchHud)
	{
		MatchHud->RemoveFromParent();
		MatchHud = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}
