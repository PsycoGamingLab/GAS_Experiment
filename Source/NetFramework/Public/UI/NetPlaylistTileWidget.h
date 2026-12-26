#pragma once

#include "CommonButtonBase.h"
#include "CoreMinimal.h"
#include "NetPlaylistTileWidget.generated.h"

class UCommonTextBlock;
class UImage;
class UMatchPlaylistData;
class UTexture2D;

/** Large tile of one playlist on the play screen. Pure view. */
UCLASS(Abstract)
class NETFRAMEWORK_API UNetPlaylistTileWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	// An empty artwork hides the image slot
	void SetPlaylist(const UMatchPlaylistData* NewPlaylist, const TSoftObjectPtr<UTexture2D>& PlaylistArtwork);

protected:
	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|PlayMode", meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> NameText;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|PlayMode", meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> DescriptionText;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|PlayMode", meta = (BindWidgetOptional))
	TObjectPtr<UImage> PlaylistImage;
};
