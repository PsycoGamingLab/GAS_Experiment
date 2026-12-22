#pragma once

#include "CoreMinimal.h"

/** C-12: the only place that knows how the backends differ. */
struct FNetBackendTraits
{
	bool bIsLanMatch = false;
	bool bUsesLobbies = false;
	bool bNeedsExplicitLogin = true;
	bool bUsesAccountPortal = false;

	static FNetBackendTraits FromSubsystemName(const FName SubsystemName)
	{
		FNetBackendTraits Traits;
		if (SubsystemName == TEXT("NULL"))
		{
			Traits.bIsLanMatch = true;
		}
		else if (SubsystemName == TEXT("STEAM"))
		{
			Traits.bUsesLobbies = true;
			Traits.bNeedsExplicitLogin = false;
		}
		else if (SubsystemName == TEXT("EOS"))
		{
			Traits.bUsesLobbies = true;
			Traits.bUsesAccountPortal = true;
		}
		return Traits;
	}
};
