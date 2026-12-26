#include "UI/NetPlaylistTileWidget.h"

#include "CommonTextBlock.h"
#include "Components/Image.h"
#include "Data/MatchPlaylistData.h"
#include "Engine/Texture2D.h"

void UNetPlaylistTileWidget::SetPlaylist(const UMatchPlaylistData* NewPlaylist, const TSoftObjectPtr<UTexture2D>& PlaylistArtwork)
{
	if (!NewPlaylist)
	{
		return;
	}

	NameText->SetText(NewPlaylist->DisplayName);

	if (DescriptionText)
	{
		DescriptionText->SetText(NewPlaylist->Description);
		DescriptionText->SetVisibility(NewPlaylist->Description.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	if (PlaylistImage)
	{
		if (PlaylistArtwork.IsNull())
		{
			PlaylistImage->SetVisibility(ESlateVisibility::Collapsed);
		}
		else
		{
			PlaylistImage->SetBrushFromSoftTexture(PlaylistArtwork);
			PlaylistImage->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
}
