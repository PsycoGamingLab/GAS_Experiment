#include "VFX/PawnLifeEffectsData.h"

FVector FPawnLifeEffect::GetScaleAt(float Seconds) const
{
	if (ScaleKeys.IsEmpty())
	{
		return FVector::OneVector;
	}

	for (int32 KeyIndex = 0; KeyIndex < ScaleKeys.Num(); ++KeyIndex)
	{
		const FPawnScaleKey& NextKey = ScaleKeys[KeyIndex];
		if (Seconds >= NextKey.Time)
		{
			continue;
		}
		if (KeyIndex == 0)
		{
			return NextKey.Scale;
		}

		const FPawnScaleKey& PreviousKey = ScaleKeys[KeyIndex - 1];
		const float Alpha = (Seconds - PreviousKey.Time) / (NextKey.Time - PreviousKey.Time);
		return UKismetMathLibrary::VEase(PreviousKey.Scale, NextKey.Scale, Alpha, NextKey.Easing);
	}
	return ScaleKeys.Last().Scale;
}

float FPawnLifeEffect::GetDuration() const
{
	return FMath::Max(EffectDelay, ScaleKeys.IsEmpty() ? 0.f : ScaleKeys.Last().Time);
}
