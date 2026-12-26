#pragma once

#include "CommonActivatableWidget.h"
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "NetPlayModeWidget.generated.h"

class UCommonButtonBase;
class UCommonTextBlock;
class UDynamicEntryBox;
class UMatchPlaylistData;
class UNetSessionSubsystem;
class UTexture2D;

/**
 * Play screen: one large tile per playlist, a click starts quick match. Pure view over the session subsystem.
 * A new mode is a new playlist asset added to the list.
 */
UCLASS(Abstract)
class NETFRAMEWORK_API UNetPlayModeWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UNetPlayModeWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeDestruct() override;
	virtual bool NativeOnHandleBackAction() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	// One tile each, in this order
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|UI|PlayMode")
	TArray<TObjectPtr<UMatchPlaylistData>> Playlists;

	// Optional picture of a playlist
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NetFramework|UI|PlayMode")
	TMap<TObjectPtr<UMatchPlaylistData>, TSoftObjectPtr<UTexture2D>> PlaylistImages;

	// Its entry class is the tile: a child of UNetPlaylistTileWidget
	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|PlayMode", meta = (BindWidget))
	TObjectPtr<UDynamicEntryBox> TileBox;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|PlayMode", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> BackButton;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|PlayMode", meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> TitleText;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|PlayMode", meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> StatusText;

private:
	void CreateTiles();
	void RefreshFromSessionState();
	void UnbindSessionEvents();
	bool IsQuickMatchRunning() const;
	// Idle and no quick match: between its steps the state is idle for a moment
	bool CanRequestMatch() const;

	void HandleBackClicked();
	void HandlePlaylistClicked(UMatchPlaylistData* Playlist);

	UFUNCTION()
	void HandleSessionStateChanged(FGameplayTag OldState, FGameplayTag NewState);

	UFUNCTION()
	void HandleSessionFailed(FGameplayTag Operation, FGameplayTag Error, const FString& BackendDetail);

	UPROPERTY(Transient)
	TObjectPtr<UNetSessionSubsystem> SessionSubsystem;
};
