#include "UI/NetLoadingScreenSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Game/MatchPhaseTags.h"
#include "Game/TeamMatchComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UI/NetLoadingScreenSettings.h"
#include "UI/NetLoadingScreenWidget.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SWidget.h"

namespace
{
	// Above every other widget
	constexpr int32 LoadingScreenLayer = 10000;
}

bool UNetLoadingScreenSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UGameInstance* OwningGameInstance = CastChecked<UGameInstance>(Outer);
	return Super::ShouldCreateSubsystem(Outer) && !OwningGameInstance->IsDedicatedServerInstance();
}

void UNetLoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FWorldDelegates::OnSeamlessTravelStart.AddUObject(this, &UNetLoadingScreenSubsystem::HandleSeamlessTravelStarted);
	FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this, &UNetLoadingScreenSubsystem::HandleHardTravelStarted);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UNetLoadingScreenSubsystem::HandleMapLoaded);
	GetGameInstance()->GetOnPawnControllerChanged().AddUniqueDynamic(this, &UNetLoadingScreenSubsystem::HandlePawnControllerChanged);
}

void UNetLoadingScreenSubsystem::Deinitialize()
{
	FWorldDelegates::OnSeamlessTravelStart.RemoveAll(this);
	FCoreUObjectDelegates::PreLoadMapWithContext.RemoveAll(this);
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	GetGameInstance()->GetOnPawnControllerChanged().RemoveDynamic(this, &UNetLoadingScreenSubsystem::HandlePawnControllerChanged);
	StopWatchingMap();
	RemoveLoadingScreen();

	Super::Deinitialize();
}

void UNetLoadingScreenSubsystem::HandleSeamlessTravelStarted(UWorld* CurrentWorld, const FString& LevelName)
{
	// Several PIE game instances can share this process
	if (CurrentWorld && CurrentWorld->GetGameInstance() == GetGameInstance())
	{
		StopWatchingMap();
		ShowLoadingScreen();
	}
}

void UNetLoadingScreenSubsystem::HandleHardTravelStarted(const FWorldContext& WorldContext, const FString& MapName)
{
	// The room closed during the travel, or the player went back to the menu
	if (WorldContext.OwningGameInstance == GetGameInstance())
	{
		StopWatchingMap();
		RemoveLoadingScreen();
	}
}

void UNetLoadingScreenSubsystem::HandleMapLoaded(UWorld* LoadedWorld)
{
	if (!bWaitingForMap || !LoadedWorld || LoadedWorld->GetGameInstance() != GetGameInstance())
	{
		return;
	}

	StopWatchingMap();
	WatchedWorld = LoadedWorld;
	LoadedWorld->GameStateSetEvent.AddUObject(this, &UNetLoadingScreenSubsystem::HandleGameStateSet);
	HandleGameStateSet(LoadedWorld->GetGameState());
}

void UNetLoadingScreenSubsystem::HandleGameStateSet(AGameStateBase* NewGameState)
{
	// On clients the GameState arrives after the map
	if (!NewGameState)
	{
		return;
	}

	UTeamMatchComponent* TeamMatch = NewGameState->FindComponentByClass<UTeamMatchComponent>();
	if (!TeamMatch)
	{
		HideLoadingScreen();
		return;
	}

	WatchedMatch = TeamMatch;
	TeamMatch->OnNetMatchPhaseChanged.AddUObject(this, &UNetLoadingScreenSubsystem::HandleMatchPhaseChanged);
	if (TeamMatch->IsInitialized())
	{
		HideIfReady();
	}
	else
	{
		TeamMatch->OnTeamMatchComponent_Initialized.AddUObject(this, &UNetLoadingScreenSubsystem::HandleMatchInitialized);
	}
}

void UNetLoadingScreenSubsystem::HandleMatchInitialized()
{
	HideIfReady();
}

void UNetLoadingScreenSubsystem::HandleMatchPhaseChanged(FGameplayTag OldPhase, FGameplayTag NewPhase)
{
	HideIfReady();
}

void UNetLoadingScreenSubsystem::HandlePawnControllerChanged(APawn* ChangedPawn, AController* NewController)
{
	const APlayerController* NewPlayer = Cast<APlayerController>(NewController);
	if (NewPlayer && NewPlayer->IsLocalController())
	{
		// On clients the controller can learn about its pawn a moment after the pawn does
		bLocalPawnArrived = true;
		HideIfReady();
	}
}

void UNetLoadingScreenSubsystem::HideIfReady()
{
	const UTeamMatchComponent* TeamMatch = WatchedMatch.Get();
	if (!LoadingWidget || !TeamMatch || !TeamMatch->IsInitialized())
	{
		return;
	}

	const FGameplayTag Phase = TeamMatch->GetPhase();
	if (Phase == NetMatchTags::Phase_Waiting)
	{
		LoadingWidget->ShowWaitingForPlayers();
	}
	else if (Phase == NetMatchTags::Phase_Preparing)
	{
		LoadingWidget->ShowStarting();
	}
	else if (Phase != NetMatchTags::Phase_Countdown || HasLocalPawn())
	{
		// Once the match runs the screen opens even without a pawn, so nobody stays behind it
		HideLoadingScreen();
	}
}

bool UNetLoadingScreenSubsystem::HasLocalPawn() const
{
	if (bLocalPawnArrived)
	{
		return true;
	}
	const APlayerController* LocalPlayerOwner = GetGameInstance()->GetFirstLocalPlayerController(WatchedWorld.Get());
	return LocalPlayerOwner && LocalPlayerOwner->GetPawn();
}

void UNetLoadingScreenSubsystem::ShowLoadingScreen()
{
	RemoveLoadingScreen();

	UGameViewportClient* GameViewport = GetGameInstance()->GetGameViewportClient();
	const TSoftClassPtr<UNetLoadingScreenWidget>& WidgetClassSetting = GetDefault<UNetLoadingScreenSettings>()->WidgetClass;
	if (!GameViewport || WidgetClassSetting.IsNull())
	{
		return;
	}

	// Synchronous on purpose: it is one small widget, and it must cover this very frame
	if (UClass* LoadedWidgetClass = WidgetClassSetting.LoadSynchronous())
	{
		LoadingWidget = CreateWidget<UNetLoadingScreenWidget>(GetGameInstance(), LoadedWidgetClass);
	}
	if (!LoadingWidget)
	{
		return;
	}

	bWaitingForMap = true;
	LoadingWidget->ShowLoading();
	LoadingContent = LoadingWidget->TakeWidget();
	GameViewport->AddViewportWidgetContent(LoadingContent.ToSharedRef(), LoadingScreenLayer);
}

void UNetLoadingScreenSubsystem::HideLoadingScreen()
{
	StopWatchingMap();
	bWaitingForMap = false;
	if (LoadingWidget)
	{
		LoadingWidget->StartFadeOut(FSimpleDelegate::CreateUObject(this, &UNetLoadingScreenSubsystem::RemoveLoadingScreen));
	}
}

void UNetLoadingScreenSubsystem::RemoveLoadingScreen()
{
	bWaitingForMap = false;
	if (LoadingContent)
	{
		if (UGameViewportClient* GameViewport = GetGameInstance()->GetGameViewportClient())
		{
			GameViewport->RemoveViewportWidgetContent(LoadingContent.ToSharedRef());
		}
		LoadingContent.Reset();
	}
	LoadingWidget = nullptr;
}

void UNetLoadingScreenSubsystem::StopWatchingMap()
{
	if (UWorld* World = WatchedWorld.Get())
	{
		World->GameStateSetEvent.RemoveAll(this);
	}
	if (UTeamMatchComponent* TeamMatch = WatchedMatch.Get())
	{
		TeamMatch->OnNetMatchPhaseChanged.RemoveAll(this);
		TeamMatch->OnTeamMatchComponent_Initialized.RemoveAll(this);
	}
	WatchedWorld.Reset();
	WatchedMatch.Reset();
	bLocalPawnArrived = false;
}
