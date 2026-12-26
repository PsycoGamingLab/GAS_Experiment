// Fill out your copyright notice in the Description page of Project Settings.


#include "AbilitySystem/Attributes/VitalAttributeSet.h"

#include "GameplayEffectExtension.h"
#include "GASExp.h"
#include "Net/UnrealNetwork.h"

void UVitalAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.f, GetMaxHealth()));

		// Adaptive net update frequency slows down an idle owner: send this change now
		if (AActor* HealthOwner = GetOwningActor())
		{
			HealthOwner->ForceNetUpdate();
		}

		UE_LOG(LogGASExp, Log, TEXT("%s health is now %.0f / %.0f"), *GetNameSafe(GetOwningActor()), GetHealth(), GetMaxHealth());

		if (GetHealth() <= 0.f)
		{
			OnVitalAttributeSet_HealthDepleted.Broadcast(Data.EffectSpec.GetEffectContext().GetInstigator());
		}
	}
}

void UVitalAttributeSet::OnRep_Health(FGameplayAttributeData PreviousHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UVitalAttributeSet, Health, PreviousHealth);
}

void UVitalAttributeSet::OnRep_MaxHealth(FGameplayAttributeData PreviousHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UVitalAttributeSet, MaxHealth, PreviousHealth);
}

void UVitalAttributeSet::OnRep_Mana(FGameplayAttributeData PreviousMana)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UVitalAttributeSet, MaxHealth, PreviousMana);
}

void UVitalAttributeSet::OnRep_MaxMana(FGameplayAttributeData PreviousMana)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UVitalAttributeSet, MaxHealth, PreviousMana);
}

void UVitalAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	// Replication logic to replicate all attributes
	DOREPLIFETIME(UVitalAttributeSet, MaxHealth);
	DOREPLIFETIME(UVitalAttributeSet, Health);
	DOREPLIFETIME(UVitalAttributeSet, Mana);
	DOREPLIFETIME(UVitalAttributeSet, MaxMana);
	
}



