#pragma once

#include "CommonActivatableWidget.h"
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "NetMainMenuWidget.generated.h"

class UCommonActivatableWidgetStack;
class UCommonButtonBase;
class UCommonTextBlock;
class UNetPlayModeWidget;
class UNetRoomBrowserWidget;
class UNetSessionSubsystem;

/** Main menu screen. Pure view: it sends requests to the session subsystem and shows its events. */
UCLASS(Abstract)
class NETFRAMEWORK_API UNetMainMenuWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	UPROPERTY(EditDefaultsOnly, Category = "NetFramework|UI|MainMenu")
	TSubclassOf<UNetRoomBrowserWidget> RoomBrowserClass;

	// Screen opened by Quick Play
	UPROPERTY(EditDefaultsOnly, Category = "NetFramework|UI|MainMenu")
	TSubclassOf<UNetPlayModeWidget> PlayModeClass;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|MainMenu", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> CreateButton;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|MainMenu", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> QuickPlayButton;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|MainMenu", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> FindRoomsButton;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|MainMenu", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> OptionsButton;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|MainMenu", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> QuitButton;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|MainMenu", meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> StatusText;

	/** Everything of the menu that is hidden while another screen is on the stack. */
	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|MainMenu", meta = (BindWidget))
	TObjectPtr<UWidget> MenuPanel;

	/** Screens opened from the menu are pushed here. */
	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|MainMenu", meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetStack> ScreenStack;

private:
	void HandleCreateClicked();
	void HandleFindRoomsClicked();
	void HandleQuickPlayClicked();
	void HandleQuitClicked();
	void HandleDisplayedScreenChanged(UCommonActivatableWidget* DisplayedScreen);
	void RefreshFromSessionState();

	UFUNCTION()
	void HandleSessionStateChanged(FGameplayTag OldState, FGameplayTag NewState);

	UFUNCTION()
	void HandleSessionFailed(FGameplayTag Operation, FGameplayTag Error, const FString& BackendDetail);

	UPROPERTY(Transient)
	TObjectPtr<UNetSessionSubsystem> SessionSubsystem;
};
