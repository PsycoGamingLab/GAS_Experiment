#pragma once

#include "CommonUserWidget.h"
#include "CoreMinimal.h"
#include "NetLoadingScreenWidget.generated.h"

class UCommonTextBlock;

/** Full screen cover while a map loads. Pure view: UNetLoadingScreenSubsystem decides when it shows and leaves. */
UCLASS(Abstract)
class NETFRAMEWORK_API UNetLoadingScreenWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	void ShowLoading();
	void ShowWaitingForPlayers();
	void ShowStarting();

	void StartFadeOut(FSimpleDelegate NewOnFadeFinished);

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|UI|Loading", meta = (ClampMin = "0", Units = "s"))
	float FadeOutSeconds = 0.35f;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|Loading", meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> StatusText;

private:
	FSimpleDelegate OnFadeFinished;
	float FadeElapsedSeconds = 0.f;
	bool bFadingOut = false;
};
