#include "UI/NetLoadingScreenWidget.h"

#include "CommonTextBlock.h"

#define LOCTEXT_NAMESPACE "NetLoadingScreen"

void UNetLoadingScreenWidget::ShowLoading()
{
	StatusText->SetText(LOCTEXT("Loading", "Loading..."));
}

void UNetLoadingScreenWidget::ShowWaitingForPlayers()
{
	StatusText->SetText(LOCTEXT("WaitingForPlayers", "Waiting for the other players..."));
}

void UNetLoadingScreenWidget::ShowStarting()
{
	StatusText->SetText(LOCTEXT("Starting", "Get ready!"));
}

void UNetLoadingScreenWidget::StartFadeOut(FSimpleDelegate NewOnFadeFinished)
{
	OnFadeFinished = MoveTemp(NewOnFadeFinished);
	FadeElapsedSeconds = 0.f;
	bFadingOut = true;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UNetLoadingScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!bFadingOut)
	{
		return;
	}

	// A long frame right after loading must not skip the whole fade
	constexpr float LongestStepSeconds = 0.05f;
	FadeElapsedSeconds += FMath::Min(InDeltaTime, LongestStepSeconds);
	SetRenderOpacity(1.f - FMath::Clamp(FadeElapsedSeconds / FMath::Max(FadeOutSeconds, UE_KINDA_SMALL_NUMBER), 0.f, 1.f));

	if (FadeElapsedSeconds >= FadeOutSeconds)
	{
		bFadingOut = false;
		OnFadeFinished.ExecuteIfBound();
	}
}

#undef LOCTEXT_NAMESPACE
