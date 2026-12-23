#include "AbilitySystem/Effects/ProjectileDamageEffect.h"

#include "AbilitySystem/Attributes/VitalAttributeSet.h"
#include "NetCombatTypes.h"

UProjectileDamageEffect::UProjectileDamageEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FSetByCallerFloat DamageMagnitude;
	DamageMagnitude.DataTag = NetCombatTags::Data_Damage;

	FGameplayModifierInfo HealthModifier;
	HealthModifier.Attribute = UVitalAttributeSet::GetHealthAttribute();
	HealthModifier.ModifierOp = EGameplayModOp::Additive;
	HealthModifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(DamageMagnitude);
	Modifiers.Add(HealthModifier);
}
