#include "UI/OverheadHealthWidget.h"

#include "CommonTextBlock.h"
#include "Components/ProgressBar.h"
#include "UI/OverheadHealthTheme.h"

#define LOCTEXT_NAMESPACE "OverheadHealthWidget"

void UOverheadHealthWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// The component may have pushed values before the widget tree existed
	RefreshView();
}

void UOverheadHealthWidget::SetDisplayedName(const FText& NewName)
{
	DisplayedName = NewName;
	RefreshView();
}

void UOverheadHealthWidget::SetTeam(int32 TeamIndex)
{
	Team = TeamIndex;
	RefreshView();
}

void UOverheadHealthWidget::SetHealth(float NewHealth, float NewMaxHealth, bool bAnimate)
{
	// A confirmation of an already shown value must not cut the trail short
	if (NewHealth == Health && NewMaxHealth == MaxHealth)
	{
		return;
	}

	// Health going back up (a prediction taken back, a respawn) removes the damage number
	if (NewHealth > Health)
	{
		DamageTextRemaining = 0.f;
	}

	const float LostHealth = Health - NewHealth;
	Health = NewHealth;
	MaxHealth = NewMaxHealth;

	if (bAnimate && LostHealth > 0.f && Theme)
	{
		// Hits in quick succession add up in the same number
		AccumulatedDamage = DamageTextRemaining > 0.f ? AccumulatedDamage + LostHealth : LostHealth;
		DamageTextRemaining = Theme->DamageTextSeconds;
		TrailDelayRemaining = Theme->TrailDelaySeconds;
		if (DamageText)
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Damage"), FMath::RoundToInt32(AccumulatedDamage));
			DamageText->SetText(FText::Format(LOCTEXT("DamageNumber", "-{Damage}"), Arguments));
		}
	}
	else
	{
		TrailPercent = GetHealthPercent();
	}

	TrailPercent = FMath::Max(TrailPercent, GetHealthPercent());
	RefreshView();
}

float UOverheadHealthWidget::GetHealthPercent() const
{
	return MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f;
}

void UOverheadHealthWidget::RefreshView()
{
	if (NameText)
	{
		NameText->SetText(DisplayedName);
	}
	if (HealthText)
	{
		HealthText->SetText(FText::AsNumber(FMath::CeilToInt32(Health)));
	}
	if (HealthBar)
	{
		HealthBar->SetPercent(GetHealthPercent());
		if (Theme)
		{
			HealthBar->SetFillColorAndOpacity(Theme->TeamColors.IsValidIndex(Team) ? Theme->TeamColors[Team] : Theme->NeutralColor);
		}
	}
	if (TrailBar)
	{
		TrailBar->SetPercent(TrailPercent);
		if (Theme)
		{
			TrailBar->SetFillColorAndOpacity(Theme->DamageTrailColor);
		}
	}
	if (DamageText && DamageTextRemaining <= 0.f)
	{
		DamageText->SetRenderOpacity(0.f);
	}
}

void UOverheadHealthWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Visual animation only
	if (!Theme)
	{
		return;
	}

	if (TrailDelayRemaining > 0.f)
	{
		TrailDelayRemaining -= InDeltaTime;
	}
	else if (TrailBar && TrailPercent > GetHealthPercent())
	{
		TrailPercent = FMath::Max(GetHealthPercent(), TrailPercent - Theme->TrailDrainPerSecond * InDeltaTime);
		TrailBar->SetPercent(TrailPercent);
	}

	if (DamageText && DamageTextRemaining > 0.f)
	{
		DamageTextRemaining -= InDeltaTime;
		const float Progress = 1.f - FMath::Clamp(DamageTextRemaining / Theme->DamageTextSeconds, 0.f, 1.f);
		DamageText->SetRenderTranslation(FVector2D(0.f, -Theme->DamageTextRise * Progress));
		DamageText->SetRenderOpacity(1.f - Progress * Progress);
	}
}

#undef LOCTEXT_NAMESPACE
