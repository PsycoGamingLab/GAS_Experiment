#include "Modules/ModuleManager.h"

#include "SPortraitStudioPanel.h"

#include "Framework/Docking/TabManager.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"

#define LOCTEXT_NAMESPACE "PortraitStudioEditor"

namespace PortraitStudioPrivate
{
	const FName PortraitStudioTabName(TEXT("PortraitStudio"));
}

class FPortraitStudioEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
			PortraitStudioPrivate::PortraitStudioTabName,
			FOnSpawnTab::CreateRaw(this, &FPortraitStudioEditorModule::SpawnPortraitStudioTab))
			.SetDisplayName(LOCTEXT("TabTitle", "Portrait Studio"))
			.SetTooltipText(LOCTEXT("TabTooltip", "Generate 2D character portraits for the UI."))
			.SetGroup(WorkspaceMenu::GetMenuStructure().GetToolsCategory())
			.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "ClassIcon.Texture2D"));

		UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FPortraitStudioEditorModule::RegisterMenus));
	}

	virtual void ShutdownModule() override
	{
		UToolMenus::UnRegisterStartupCallback(this);
		UToolMenus::UnregisterOwner(this);
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(PortraitStudioPrivate::PortraitStudioTabName);
	}

private:
	TSharedRef<SDockTab> SpawnPortraitStudioTab(const FSpawnTabArgs& SpawnTabArgs)
	{
		return SNew(SDockTab)
			.TabRole(ETabRole::NomadTab)
			[
				SNew(SPortraitStudioPanel)
			];
	}

	void RegisterMenus()
	{
		FToolMenuOwnerScoped OwnerScoped(this);

		UToolMenu* WindowMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Window");
		FToolMenuSection& Section = WindowMenu->FindOrAddSection("PortraitStudio", LOCTEXT("SectionLabel", "Portrait Studio"));
		Section.AddMenuEntry(
			"OpenPortraitStudio",
			LOCTEXT("MenuEntry", "Portrait Studio"),
			LOCTEXT("MenuEntryTooltip", "Open the Portrait Studio to generate character icons."),
			FSlateIcon(FAppStyle::GetAppStyleSetName(), "ClassIcon.Texture2D"),
			FUIAction(FExecuteAction::CreateLambda([]()
			{
				FGlobalTabmanager::Get()->TryInvokeTab(PortraitStudioPrivate::PortraitStudioTabName);
			})));
	}
};

IMPLEMENT_MODULE(FPortraitStudioEditorModule, PortraitStudioEditor)

#undef LOCTEXT_NAMESPACE
