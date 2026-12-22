#pragma once

#include "CommonActivatableWidget.h"
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "NetSessionTypes.h"
#include "NetRoomBrowserWidget.generated.h"

class UCommonButtonBase;
class UCommonButtonGroupBase;
class UCommonTextBlock;
class UNetRoomRowWidget;
class UNetSessionSubsystem;
class UPanelWidget;

/** List of the open rooms: select one and join it. Pure view over the session subsystem. */
UCLASS(Abstract)
class NETFRAMEWORK_API UNetRoomBrowserWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UNetRoomBrowserWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeDestruct() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	UPROPERTY(EditDefaultsOnly, Category = "NetFramework|UI|RoomBrowser")
	TSubclassOf<UNetRoomRowWidget> RoomRowClass;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|RoomBrowser", meta = (BindWidget))
	TObjectPtr<UPanelWidget> RoomList;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|RoomBrowser", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> JoinButton;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|RoomBrowser", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> RefreshButton;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|RoomBrowser", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> BackButton;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|RoomBrowser", meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> StatusText;

private:
	void RefreshRooms();
	void ClearRooms();
	void JoinSelectedRoom();
	void UpdateButtons();
	void UnbindSessionEvents();
	UNetRoomRowWidget* GetSelectedRoom() const;

	void HandleBackClicked();
	void HandleRoomSelectionChanged(UCommonButtonBase* SelectedButton, int32 SelectedIndex);
	void HandleRoomDoubleClicked();

	UFUNCTION()
	void HandleSessionStateChanged(FGameplayTag OldState, FGameplayTag NewState);

	UFUNCTION()
	void HandleSessionsFound(const TArray<FNetSessionInfo>& Sessions);

	UFUNCTION()
	void HandleSessionFailed(FGameplayTag Operation, FGameplayTag Error, const FString& BackendDetail);

	UPROPERTY(Transient)
	TObjectPtr<UNetSessionSubsystem> SessionSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UCommonButtonGroupBase> RoomButtonGroup;
};
