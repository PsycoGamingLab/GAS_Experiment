// Countdown widget: legge lo stato dal GameState (replicato) e anima i secondi.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CountdownWidget.generated.h"

class UTextBlock;
class UProgressBar;
class ANetworkingGameState;

/**
 * Widget "solo vista": non possiede nessuna logica di gioco.
 * Ogni frame legge dal GameState (che e' gia' replicato a tutti i client):
 *  - bCountdownActive      -> mostrare / nascondere
 *  - CountdownEndTime      -> tempo del SERVER a cui finisce il countdown
 *  - GetServerWorldTimeSeconds() -> tempo del server stimato dal client
 * Poiche' tutti i client calcolano "fine - adesso" con lo stesso orologio server,
 * vedono tutti gli stessi secondi (anche chi entra a countdown gia' avviato).
 *
 * L'animazione dei secondi e' fatta con RenderTransform (traslazione/scala/opacita'),
 * quindi non servono asset di animazione e funziona subito.
 */
UCLASS(Blueprintable)
class NETFRAMEWORK_API UCountdownWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	// ---- Widget da creare con QUESTO nome nel Designer del Blueprint figlio ----

	/** Secondo attuale (entra dall'alto). Obbligatorio. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TXT_Current;

	/** Secondo precedente (esce verso il basso). Obbligatorio, va sovrapposto a TXT_Current (Overlay). */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TXT_Previous;

	/** Barra che si svuota. Opzionale. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> PB_Progress;

	// ---- Parametri di stile (modificabili nel Blueprint, nessun numero magico nel codice) ----

	/** Durata dell'animazione di cambio secondo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Countdown|Animation", meta = (ClampMin = "0.05", ClampMax = "1.0", Units = "s"))
	float TransitionDuration = 0.35f;

	/** Di quanto (in pixel) scivola il numero. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Countdown|Animation", meta = (ClampMin = "0.0"))
	float SlideDistance = 90.f;

	/** Scala di partenza del nuovo numero (effetto "pop"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Countdown|Animation", meta = (ClampMin = "0.5", ClampMax = "3.0"))
	float EnterStartScale = 1.4f;

	/** Velocita' di comparsa/scomparsa dell'intero widget. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Countdown|Animation", meta = (ClampMin = "0.0"))
	float FadeSpeed = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Countdown|Style")
	FLinearColor NormalColor = FLinearColor::White;

	/** Colore quando mancano pochi secondi. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Countdown|Style")
	FLinearColor UrgentColor = FLinearColor(1.f, 0.25f, 0.2f, 1.f);

	/** Da quanti secondi in giu' si usa UrgentColor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Countdown|Style", meta = (ClampMin = "0"))
	int32 UrgentThresholdSeconds = 3;

	/** Testo mostrato a 0 secondi. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Countdown|Style")
	FText ZeroText;

	/** Evento per far aggiungere a Blueprint suoni/effetti ad ogni cambio di secondo. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Countdown")
	void OnSecondChanged(int32 NewSecond);

	// ---- UUserWidget ----
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	/** Cerca il GameState ogni volta che serve: sui client puo' arrivare DOPO la creazione del widget. */
	const ANetworkingGameState* ResolveGameState() const;

	void BeginSecondTransition(int32 NewSecond);
	void UpdateTransition(float InDeltaTime);
	void ApplyVisuals(float EasedAlpha);

	/** Secondo attualmente mostrato (INDEX_NONE = niente mostrato). */
	int32 DisplayedSecond = INDEX_NONE;

	float TransitionElapsed = 0.f;

	/** Opacita' complessiva corrente (0 = nascosto, 1 = visibile). */
	float CurrentOpacity = 0.f;
};
