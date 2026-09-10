#include "NetFramework.h"

#include "NetFrameworkModuleSettings.h"
#include "HAL/IConsoleManager.h"

#define LOCTEXT_NAMESPACE "FNetFrameworkModule"

void FNetFrameworkModule::StartupModule()
{
#if WITH_EDITOR
	if (GetDefault<UNetFrameworkSettings>()->bAutoEnableSeamlessTravelInEditor)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("net.AllowPIESeamlessTravel")))
		{
			CVar->Set(1, ECVF_SetByCode);
		}
	}
#endif
    
}

void FNetFrameworkModule::ShutdownModule()
{
    
}

#undef LOCTEXT_NAMESPACE
    
IMPLEMENT_MODULE(FNetFrameworkModule, NetFramework)