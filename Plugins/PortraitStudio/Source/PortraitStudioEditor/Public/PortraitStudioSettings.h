#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "PortraitStudioSettings.generated.h"

/**
 * User settings of the Portrait Studio (saved per user, not shared through source control).
 * The camera is placed relative to the character: the character faces +X after MeshYawDegrees,
 * the camera looks at it from the +X side, rotated by ViewYawDegrees / ViewPitchDegrees.
 */
UCLASS(Config = EditorPerProjectUserSettings, meta = (DisplayName = "Portrait Studio"))
class UPortraitStudioSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UPortraitStudioSettings();

	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	// --- Output ---

	// Content folder where the portrait textures are created.
	UPROPERTY(EditAnywhere, Config, Category = "Output", meta = (ContentDir, LongPackageName))
	FDirectoryPath OutputFolder;

	// Prefix of the texture name. The final name is Prefix + PawnData asset name.
	UPROPERTY(EditAnywhere, Config, Category = "Output")
	FString AssetPrefix;

	// When true, the generated texture is also assigned to UPawnData::Portrait (and the data asset is saved).
	UPROPERTY(EditAnywhere, Config, Category = "Output")
	bool bAssignToPawnData;

	// --- Image ---

	// Final texture size in pixels (each axis is clamped to 32..4096).
	UPROPERTY(EditAnywhere, Config, Category = "Image")
	FIntPoint Resolution;

	// The image is captured at Resolution * SupersampleFactor and scaled down, for smoother edges.
	UPROPERTY(EditAnywhere, Config, Category = "Image", meta = (ClampMin = "1", ClampMax = "4"))
	int32 SupersampleFactor;

	UPROPERTY(EditAnywhere, Config, Category = "Image")
	bool bTransparentBackground;

	// Used only when the background is not transparent.
	UPROPERTY(EditAnywhere, Config, Category = "Image", meta = (EditCondition = "!bTransparentBackground"))
	FLinearColor BackgroundColor;

	// --- Pose ---

	// Yaw applied to the mesh so that the character faces +X. Standard UE mannequins need -90.
	UPROPERTY(EditAnywhere, Config, Category = "Pose")
	float MeshYawDegrees;

	// Time of the idle animation used for the pose (0 = first frame). Ignored if the PawnData has no idle animation.
	UPROPERTY(EditAnywhere, Config, Category = "Pose", meta = (ClampMin = "0.0"))
	float AnimationTimeSeconds;

	// --- Camera ---

	UPROPERTY(EditAnywhere, Config, Category = "Camera", meta = (ClampMin = "5.0", ClampMax = "90.0"))
	float FieldOfViewDegrees;

	// Portion of the character height that is framed, measured from the top of the head.
	// 0.3 = head and shoulders (bust), 1.0 = full body.
	UPROPERTY(EditAnywhere, Config, Category = "Camera", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float FramedHeightFraction;

	// Moves the framing up (+) or down (-), as a fraction of the character height.
	UPROPERTY(EditAnywhere, Config, Category = "Camera", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float VerticalOffsetFraction;

	// Horizontal rotation of the camera around the character. 0 = front view, 90 = side profile.
	UPROPERTY(EditAnywhere, Config, Category = "Camera", meta = (ClampMin = "-180.0", ClampMax = "180.0"))
	float ViewYawDegrees;

	UPROPERTY(EditAnywhere, Config, Category = "Camera", meta = (ClampMin = "-60.0", ClampMax = "60.0"))
	float ViewPitchDegrees;

	// Extra space around the subject (1.0 = tight, 1.2 = 20% margin).
	UPROPERTY(EditAnywhere, Config, Category = "Camera", meta = (ClampMin = "0.5", ClampMax = "3.0"))
	float FramingPadding;

	// --- Lighting ---
	// Light rotations are relative to the camera: yaw 180 shines from the camera towards the character.

	UPROPERTY(EditAnywhere, Config, Category = "Lighting")
	float KeyLightIntensity;

	UPROPERTY(EditAnywhere, Config, Category = "Lighting")
	FLinearColor KeyLightColor;

	UPROPERTY(EditAnywhere, Config, Category = "Lighting")
	FRotator KeyLightRotation;

	UPROPERTY(EditAnywhere, Config, Category = "Lighting")
	float FillLightIntensity;

	UPROPERTY(EditAnywhere, Config, Category = "Lighting")
	FLinearColor FillLightColor;

	UPROPERTY(EditAnywhere, Config, Category = "Lighting")
	FRotator FillLightRotation;

	UPROPERTY(EditAnywhere, Config, Category = "Lighting")
	float RimLightIntensity;

	UPROPERTY(EditAnywhere, Config, Category = "Lighting")
	FLinearColor RimLightColor;

	UPROPERTY(EditAnywhere, Config, Category = "Lighting")
	FRotator RimLightRotation;

	// Manual exposure (EV). Raise it if the portrait is too dark, lower it if it is burnt out.
	UPROPERTY(EditAnywhere, Config, Category = "Lighting", meta = (ClampMin = "-8.0", ClampMax = "8.0"))
	float ExposureCompensation;

	// --- Debug ---

	// Renders the unlit base colour instead of the lit image. Use it to check whether a black portrait is a lighting problem.
	UPROPERTY(EditAnywhere, Config, Category = "Debug")
	bool bDebugShowBaseColor;
};
