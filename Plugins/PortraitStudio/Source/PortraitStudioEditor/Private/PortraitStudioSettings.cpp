#include "PortraitStudioSettings.h"

UPortraitStudioSettings::UPortraitStudioSettings()
{
	OutputFolder.Path = TEXT("/Game/UI/Portraits");
	AssetPrefix = TEXT("T_Portrait_");
	bAssignToPawnData = true;

	Resolution = FIntPoint(512, 512);
	SupersampleFactor = 2;
	bTransparentBackground = true;
	BackgroundColor = FLinearColor(0.02f, 0.02f, 0.02f, 1.f);

	MeshYawDegrees = -90.f;
	AnimationTimeSeconds = 0.f;

	FieldOfViewDegrees = 25.f;
	FramedHeightFraction = 0.3f;
	VerticalOffsetFraction = 0.f;
	ViewYawDegrees = 25.f;
	ViewPitchDegrees = 0.f;
	FramingPadding = 1.1f;

	KeyLightIntensity = 6.f;
	KeyLightColor = FLinearColor(1.f, 0.95f, 0.88f);
	KeyLightRotation = FRotator(-35.f, 145.f, 0.f);

	FillLightIntensity = 2.f;
	FillLightColor = FLinearColor(0.75f, 0.85f, 1.f);
	FillLightRotation = FRotator(-10.f, 230.f, 0.f);

	RimLightIntensity = 4.f;
	RimLightColor = FLinearColor(0.7f, 0.8f, 1.f);
	RimLightRotation = FRotator(-25.f, 20.f, 0.f);

	ExposureCompensation = 0.f;
	bDebugShowBaseColor = false;
}
