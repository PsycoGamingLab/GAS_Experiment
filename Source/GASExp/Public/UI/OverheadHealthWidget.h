#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "OverheadHealthWidget.generated.h"

class UCommonTextBlock;
class UOverheadHealthTheme;
class UProgressBar;

/** Pure view: name, health bar with damage trail and floating damage number */
UCLASS(Abstract)
class GASEXP_API UOverheadHealthWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	void SetDisplayedName(const FText& NewName);
	void SetTeam(int32 TeamIndex);

	// A drop from the previous value shows the trail and the damage number
	void SetHealth(float NewHealth, float NewMaxHealth, bool bAnimate);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Overhead Health")
	TObjectPtr<UOverheadHealthTheme> Theme;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> NameText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> HealthText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> DamageText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> HealthBar;

	// Behind HealthBar
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> TrailBar;

private:
	FText DisplayedName;
	float Health = 0.f;
	float MaxHealth = 0.f;
	float TrailPercent = 0.f;
	float TrailDelayRemaining = 0.f;
	float DamageTextRemaining = 0.f;
	float AccumulatedDamage = 0.f;
	int32 Team = INDEX_NONE;

	float GetHealthPercent() const;
	void RefreshView();
};
