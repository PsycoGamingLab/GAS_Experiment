#pragma once

#include "CoreMinimal.h"

class UPawnData;
class UTexture2D;
class UPortraitStudioSettings;

DECLARE_LOG_CATEGORY_EXTERN(LogPortraitStudio, Log, All);

/**
 * Renders a portrait of a UPawnData in an isolated preview scene and saves it as a texture.
 * Editor only. Everything runs synchronously on the game thread; no timers or polling.
 */
class FPortraitCapturer
{
public:
	/** Renders the portrait into OutPixels (BGRA8, OutSize.X * OutSize.Y). Nothing is saved. */
	static bool RenderPortrait(UPawnData* PawnData, const UPortraitStudioSettings& Settings, TArray<FColor>& OutPixels, FIntPoint& OutSize, FString& OutError);

	/** Creates or updates the portrait texture asset and saves it. Returns the texture, or nullptr on failure. */
	static UTexture2D* SavePortraitTexture(const UPawnData* PawnData, const TArray<FColor>& Pixels, const FIntPoint& Size, const UPortraitStudioSettings& Settings, FString& OutError);

	/** Full pipeline: render, save the texture, optionally assign it to PawnData->Portrait and save the data asset. */
	static bool GeneratePortrait(UPawnData* PawnData, const UPortraitStudioSettings& Settings, FString& OutError);

	/** Creates a transient texture (not saved) used to preview the result in the panel. */
	static UTexture2D* CreatePreviewTexture(const TArray<FColor>& Pixels, const FIntPoint& Size);
};
