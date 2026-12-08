#include "UI/CountdownWidget.h"

#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Game/NetworkingGameState.h"

void UCountdownWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// I widget BindWidget sono gia' validi qui. Non tocchiamo il GameState:
	// non e' garantito che esista ancora. Partiamo semplicemente "invisibili".
	// NB: NON usiamo Collapsed/Hidden su noi stessi, perche' un widget non visibile
	// non riceve piu' NativeTick e non si riaccenderebbe mai. Usiamo l'opacita'.
	SetRenderOpacity(0.f);
	CurrentOpacity = 0.f;
}

const ANetworkingGameState* UCountdownWidget::ResolveGameState() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetGameState<ANetworkingGameState>() : nullptr;
}

void UCountdownWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const ANetworkingGameState* GS = ResolveGameState();
	const bool bActive = GS && GS->IsCountdownActive();

	// Fade in/out dell'intero widget
	const float TargetOpacity = bActive ? 1.f : 0.f;
	CurrentOpacity = FMath::FInterpConstantTo(CurrentOpacity, TargetOpacity, InDeltaTime, FadeSpeed);
	SetRenderOpacity(CurrentOpacity);

	if (!bActive)
	{
		// Reset: al prossimo countdown la prima cifra entra pulita
		DisplayedSecond = INDEX_NONE;
		return;
	}

	const float Remaining = GS->GetRemainingCountdownTime();
	const int32 Second = FMath::CeilToInt(Remaining);

	if (Second != DisplayedSecond)
	{
		BeginSecondTransition(Second);
	}

	UpdateTransition(InDeltaTime);

	if (PB_Progress && GS->CountdownDuration > KINDA_SMALL_NUMBER)
	{
		PB_Progress->SetPercent(FMath::Clamp(Remaining / GS->CountdownDuration, 0.f, 1.f));
	}
}

void UCountdownWidget::BeginSecondTransition(int32 NewSecond)
{
	if (!TXT_Current || !TXT_Previous)
	{
		return;
	}

	const bool bFirstValue = (DisplayedSecond == INDEX_NONE);

	// Il vecchio "attuale" diventa il "precedente" che scivola via
	TXT_Previous->SetText(bFirstValue ? FText::GetEmpty() : TXT_Current->GetText());
	TXT_Previous->SetColorAndOpacity(TXT_Current->GetColorAndOpacity());

	const bool bZero = (NewSecond <= 0) && !ZeroText.IsEmpty();
	TXT_Current->SetText(bZero ? ZeroText : FText::AsNumber(FMath::Max(0, NewSecond)));
	TXT_Current->SetColorAndOpacity(FSlateColor(NewSecond <= UrgentThresholdSeconds ? UrgentColor : NormalColor));

	DisplayedSecond = NewSecond;
	TransitionElapsed = 0.f;

	OnSecondChanged(NewSecond);
}

void UCountdownWidget::UpdateTransition(float InDeltaTime)
{
	TransitionElapsed = FMath::Min(TransitionElapsed + InDeltaTime, TransitionDuration);
	const float Alpha = TransitionDuration > KINDA_SMALL_NUMBER ? TransitionElapsed / TransitionDuration : 1.f;

	// Ease-out cubico: parte veloce, rallenta alla fine
	const float Eased = 1.f - FMath::Pow(1.f - Alpha, 3.f);
	ApplyVisuals(Eased);
}

void UCountdownWidget::ApplyVisuals(float EasedAlpha)
{
	if (!TXT_Current || !TXT_Previous)
	{
		return;
	}

	// Numero nuovo: entra dall'alto, si ingrandisce poi si assesta, appare in dissolvenza
	TXT_Current->SetRenderTranslation(FVector2D(0.f, FMath::Lerp(-SlideDistance, 0.f, EasedAlpha)));
	TXT_Current->SetRenderScale(FVector2D(FMath::Lerp(EnterStartScale, 1.f, EasedAlpha)));
	TXT_Current->SetRenderOpacity(EasedAlpha);

	// Numero vecchio: scende verso il basso e svanisce
	TXT_Previous->SetRenderTranslation(FVector2D(0.f, FMath::Lerp(0.f, SlideDistance, EasedAlpha)));
	TXT_Previous->SetRenderOpacity(1.f - EasedAlpha);
}
