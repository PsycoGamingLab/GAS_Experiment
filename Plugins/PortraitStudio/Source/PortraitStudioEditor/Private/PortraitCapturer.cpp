#include "PortraitCapturer.h"

#include "PortraitStudioSettings.h"
#include "Data/PawnData.h"

#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Animation/AnimationAsset.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "FileHelpers.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "PreviewScene.h"
#include "ShaderCompiler.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

DEFINE_LOG_CATEGORY(LogPortraitStudio);

namespace PortraitCapturerPrivate
{
	constexpr int32 MinResolution = 32;
	constexpr int32 MaxResolution = 4096;

	UTextureRenderTarget2D* CreateRenderTarget(const ETextureRenderTargetFormat Format, const int32 Width, const int32 Height)
	{
		UTextureRenderTarget2D* RenderTarget = NewObject<UTextureRenderTarget2D>(GetTransientPackage());
		RenderTarget->RenderTargetFormat = Format;
		RenderTarget->ClearColor = FLinearColor::Black;
		RenderTarget->bAutoGenerateMips = false;
		RenderTarget->InitAutoFormat(Width, Height);
		RenderTarget->UpdateResourceImmediate(true);
		return RenderTarget;
	}
}

bool FPortraitCapturer::RenderPortrait(UPawnData* PawnData, const UPortraitStudioSettings& Settings, TArray<FColor>& OutPixels, FIntPoint& OutSize, FString& OutError)
{
	using namespace PortraitCapturerPrivate;

	if (!IsValid(PawnData))
	{
		OutError = TEXT("Invalid PawnData.");
		return false;
	}
	if (PawnData->PreviewParts.IsEmpty())
	{
		OutError = FString::Printf(TEXT("%s has no PreviewParts."), *PawnData->GetName());
		return false;
	}

	USkeletalMesh* LeaderMesh = PawnData->PreviewParts[0].Mesh.LoadSynchronous();
	if (!LeaderMesh)
	{
		OutError = FString::Printf(TEXT("%s: the first PreviewPart has no mesh."), *PawnData->GetName());
		return false;
	}

	const int32 SupersampleFactor = FMath::Clamp(Settings.SupersampleFactor, 1, 4);
	OutSize = FIntPoint(
		FMath::Clamp(Settings.Resolution.X, MinResolution, MaxResolution),
		FMath::Clamp(Settings.Resolution.Y, MinResolution, MaxResolution));
	const int32 CaptureWidth = OutSize.X * SupersampleFactor;
	const int32 CaptureHeight = OutSize.Y * SupersampleFactor;

	// Isolated world: no default lighting, no sky, nothing from the open level.
	FPreviewScene PreviewScene(FPreviewScene::ConstructionValues().SetCreateDefaultLighting(false));

	// --- Character: first part is the leader, the others follow its pose ---
	TArray<USkeletalMeshComponent*> PartComponents;

	auto ApplyMaterialOverrides = [](USkeletalMeshComponent* MeshComponent, const FPawnPreviewPart& Part)
	{
		for (int32 SlotIndex = 0; SlotIndex < Part.MaterialOverrides.Num(); ++SlotIndex)
		{
			if (UMaterialInterface* Material = Part.MaterialOverrides[SlotIndex].LoadSynchronous())
			{
				MeshComponent->SetMaterial(SlotIndex, Material);
			}
		}
	};

	USkeletalMeshComponent* LeaderComponent = NewObject<USkeletalMeshComponent>(GetTransientPackage());
	LeaderComponent->SetSkeletalMesh(LeaderMesh);
	ApplyMaterialOverrides(LeaderComponent, PawnData->PreviewParts[0]);
	LeaderComponent->SetForcedLOD(1);
	LeaderComponent->SetTextureForceResidentFlag(true);

	UAnimationAsset* IdleAnimation = PawnData->IdleAnimation.LoadSynchronous();
	if (IdleAnimation)
	{
		LeaderComponent->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		LeaderComponent->SetAnimation(IdleAnimation);
	}

	PreviewScene.AddComponent(LeaderComponent, FTransform(FRotator(0.f, Settings.MeshYawDegrees, 0.f)));
	PartComponents.Add(LeaderComponent);

	for (int32 PartIndex = 1; PartIndex < PawnData->PreviewParts.Num(); ++PartIndex)
	{
		const FPawnPreviewPart& Part = PawnData->PreviewParts[PartIndex];
		USkeletalMesh* PartMesh = Part.Mesh.LoadSynchronous();
		if (!PartMesh)
		{
			continue;
		}

		USkeletalMeshComponent* PartComponent = NewObject<USkeletalMeshComponent>(GetTransientPackage());
		PartComponent->SetSkeletalMesh(PartMesh);
		ApplyMaterialOverrides(PartComponent, Part);
		PartComponent->SetForcedLOD(1);
		PartComponent->SetTextureForceResidentFlag(true);
		PartComponent->SetupAttachment(LeaderComponent);
		PreviewScene.AddComponent(PartComponent, FTransform::Identity);
		PartComponent->SetLeaderPoseComponent(LeaderComponent);
		PartComponents.Add(PartComponent);
	}

	// Evaluate the pose now, so the bounds below match what will be rendered.
	LeaderComponent->SetPosition(Settings.AnimationTimeSeconds, false);
	LeaderComponent->TickAnimation(0.f, false);
	LeaderComponent->RefreshBoneTransforms();
	LeaderComponent->FinalizeBoneTransform();

	FBox CombinedBounds(ForceInit);
	for (USkeletalMeshComponent* PartComponent : PartComponents)
	{
		PartComponent->UpdateBounds();
		PartComponent->MarkRenderTransformDirty();
		CombinedBounds += PartComponent->Bounds.GetBox();
	}
	if (!CombinedBounds.IsValid)
	{
		OutError = FString::Printf(TEXT("%s: could not compute the character bounds."), *PawnData->GetName());
		return false;
	}

	// --- Lights (rotations are relative to the camera yaw) ---
	auto AddDirectionalLight = [&PreviewScene, &Settings](const FRotator& RelativeRotation, const float Intensity, const FLinearColor& Color)
	{
		UDirectionalLightComponent* LightComponent = NewObject<UDirectionalLightComponent>(GetTransientPackage());
		// Movable: a Stationary light has no baked data in this transient scene and would contribute nothing.
		LightComponent->SetMobility(EComponentMobility::Movable);
		LightComponent->SetIntensity(Intensity);
		LightComponent->SetLightColor(Color);
		LightComponent->SetCastShadows(true);
		const FRotator WorldRotation(RelativeRotation.Pitch, RelativeRotation.Yaw + Settings.ViewYawDegrees, 0.f);
		PreviewScene.AddComponent(LightComponent, FTransform(WorldRotation));
	};
	AddDirectionalLight(Settings.KeyLightRotation, Settings.KeyLightIntensity, Settings.KeyLightColor);
	AddDirectionalLight(Settings.FillLightRotation, Settings.FillLightIntensity, Settings.FillLightColor);
	AddDirectionalLight(Settings.RimLightRotation, Settings.RimLightIntensity, Settings.RimLightColor);

	// --- Camera framing ---
	const FVector BoundsCenter = CombinedBounds.GetCenter();
	const FVector BoundsExtent = CombinedBounds.GetExtent();
	const float CharacterHeight = CombinedBounds.Max.Z - CombinedBounds.Min.Z;
	const float FramedHeight = CharacterHeight * FMath::Clamp(Settings.FramedHeightFraction, 0.05f, 1.f);
	const float FocusHeight = CombinedBounds.Max.Z - (FramedHeight * 0.5f) + (CharacterHeight * Settings.VerticalOffsetFraction);
	const FVector FocusPoint(BoundsCenter.X, BoundsCenter.Y, FocusHeight);

	const float HalfFieldOfViewRadians = FMath::DegreesToRadians(FMath::Clamp(Settings.FieldOfViewDegrees, 5.f, 90.f) * 0.5f);
	const float CameraDistance = ((FramedHeight * 0.5f * Settings.FramingPadding) / FMath::Tan(HalfFieldOfViewRadians)) + FMath::Max(BoundsExtent.X, BoundsExtent.Y);

	const FRotator CameraOrbit(Settings.ViewPitchDegrees, Settings.ViewYawDegrees, 0.f);
	const FVector CameraLocation = FocusPoint + CameraOrbit.RotateVector(FVector(CameraDistance, 0.f, 0.f));
	const FRotator CameraRotation = (FocusPoint - CameraLocation).Rotation();

	USceneCaptureComponent2D* CaptureComponent = NewObject<USceneCaptureComponent2D>(GetTransientPackage());
	CaptureComponent->bCaptureEveryFrame = false;
	CaptureComponent->bCaptureOnMovement = false;
	CaptureComponent->bAlwaysPersistRenderingState = true;
	CaptureComponent->ProjectionType = ECameraProjectionMode::Perspective;
	CaptureComponent->FOVAngle = Settings.FieldOfViewDegrees;

	// Keep the background empty and the exposure fixed so every portrait looks the same.
	CaptureComponent->ShowFlags.SetAtmosphere(false);
	CaptureComponent->ShowFlags.SetFog(false);
	CaptureComponent->ShowFlags.SetVolumetricFog(false);
	CaptureComponent->ShowFlags.SetCloud(false);
	CaptureComponent->ShowFlags.SetMotionBlur(false);
	CaptureComponent->PostProcessSettings.bOverride_AutoExposureMethod = true;
	CaptureComponent->PostProcessSettings.AutoExposureMethod = AEM_Manual;
	// Manual exposure derives its EV from the physical camera values (defaults give EV100 ~ 10, far too dark for
	// lux-based lights). ISO 100, f/1 and a 1 second shutter give EV100 = 0, so ExposureCompensation is the only knob.
	CaptureComponent->PostProcessSettings.bOverride_CameraISO = true;
	CaptureComponent->PostProcessSettings.CameraISO = 100.f;
	CaptureComponent->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
	CaptureComponent->PostProcessSettings.DepthOfFieldFstop = 1.f;
	CaptureComponent->PostProcessSettings.bOverride_CameraShutterSpeed = true;
	CaptureComponent->PostProcessSettings.CameraShutterSpeed = 1.f;
	CaptureComponent->PostProcessSettings.bOverride_AutoExposureBias = true;
	CaptureComponent->PostProcessSettings.AutoExposureBias = Settings.ExposureCompensation;
	CaptureComponent->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
	CaptureComponent->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	CaptureComponent->PostProcessSettings.bOverride_ReflectionMethod = true;
	CaptureComponent->PostProcessSettings.ReflectionMethod = EReflectionMethod::None;

	PreviewScene.AddComponent(CaptureComponent, FTransform(CameraRotation, CameraLocation));
	PreviewScene.GetWorld()->SendAllEndOfFrameUpdates();

	// Materials and textures must be ready before capturing, otherwise the first frame is a placeholder.
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (GShaderCompilingManager)
	{
		GShaderCompilingManager->FinishAllCompilation();
	}

	// --- Capture: colour (tonemapped LDR) and opacity (alpha of the HDR scene colour = inverse opacity) ---
	TStrongObjectPtr<UTextureRenderTarget2D> ColorTarget(CreateRenderTarget(RTF_RGBA8_SRGB, CaptureWidth, CaptureHeight));
	TStrongObjectPtr<UTextureRenderTarget2D> OpacityTarget(CreateRenderTarget(RTF_RGBA16f, CaptureWidth, CaptureHeight));

	CaptureComponent->TextureTarget = ColorTarget.Get();
	// Debug: BaseColor shows the unlit albedo, to tell a lighting problem from a rendering problem.
	CaptureComponent->CaptureSource = Settings.bDebugShowBaseColor ? SCS_BaseColor : SCS_FinalColorLDR;
	CaptureComponent->CaptureScene();

	CaptureComponent->TextureTarget = OpacityTarget.Get();
	CaptureComponent->CaptureSource = SCS_SceneColorHDR;
	CaptureComponent->CaptureScene();

	FlushRenderingCommands();

	TArray<FColor> ColorPixels;
	TArray<FLinearColor> OpacityPixels;
	const bool bColorRead = ColorTarget->GameThread_GetRenderTargetResource()->ReadPixels(ColorPixels);
	const bool bOpacityRead = OpacityTarget->GameThread_GetRenderTargetResource()->ReadLinearColorPixels(OpacityPixels);
	const int32 ExpectedPixelCount = CaptureWidth * CaptureHeight;
	if (!bColorRead || !bOpacityRead || ColorPixels.Num() != ExpectedPixelCount || OpacityPixels.Num() != ExpectedPixelCount)
	{
		OutError = FString::Printf(TEXT("%s: reading back the render target failed."), *PawnData->GetName());
		return false;
	}

	// Diagnostics: brightest colour among the pixels that belong to the character.
	{
		int32 OpaquePixelCount = 0;
		int32 BrightestChannel = 0;
		int64 ChannelSum = 0;
		for (int32 PixelIndex = 0; PixelIndex < ExpectedPixelCount; ++PixelIndex)
		{
			if (OpacityPixels[PixelIndex].A < 0.5f)
			{
				++OpaquePixelCount;
				const FColor& PixelColor = ColorPixels[PixelIndex];
				BrightestChannel = FMath::Max3<int32>(BrightestChannel, PixelColor.R, FMath::Max(PixelColor.G, PixelColor.B));
				ChannelSum += PixelColor.R + PixelColor.G + PixelColor.B;
			}
		}
		UE_LOG(LogPortraitStudio, Log, TEXT("%s: %d character pixels, brightest channel %d/255, average %.1f/255, bounds height %.1f, camera distance %.1f"),
			*PawnData->GetName(), OpaquePixelCount, BrightestChannel,
			OpaquePixelCount > 0 ? static_cast<double>(ChannelSum) / (OpaquePixelCount * 3.0) : 0.0, CharacterHeight, CameraDistance);
	}

	// --- Combine and downsample (box filter) ---
	const FColor BackgroundColor = Settings.BackgroundColor.ToFColor(true);
	const float SampleWeight = 1.f / static_cast<float>(SupersampleFactor * SupersampleFactor);

	OutPixels.SetNumUninitialized(OutSize.X * OutSize.Y);
	for (int32 OutputY = 0; OutputY < OutSize.Y; ++OutputY)
	{
		for (int32 OutputX = 0; OutputX < OutSize.X; ++OutputX)
		{
			float SumRed = 0.f;
			float SumGreen = 0.f;
			float SumBlue = 0.f;
			float SumOpacity = 0.f;

			for (int32 SampleY = 0; SampleY < SupersampleFactor; ++SampleY)
			{
				for (int32 SampleX = 0; SampleX < SupersampleFactor; ++SampleX)
				{
					const int32 SourceIndex = ((OutputY * SupersampleFactor) + SampleY) * CaptureWidth + (OutputX * SupersampleFactor) + SampleX;
					const FColor& SourceColor = ColorPixels[SourceIndex];
					SumRed += SourceColor.R;
					SumGreen += SourceColor.G;
					SumBlue += SourceColor.B;
					SumOpacity += FMath::Clamp(1.f - OpacityPixels[SourceIndex].A, 0.f, 1.f);
				}
			}

			// The colour was rendered over black, so it is already multiplied by the opacity.
			const float PremultipliedRed = SumRed * SampleWeight;
			const float PremultipliedGreen = SumGreen * SampleWeight;
			const float PremultipliedBlue = SumBlue * SampleWeight;
			const float Opacity = SumOpacity * SampleWeight;

			FColor& OutputColor = OutPixels[(OutputY * OutSize.X) + OutputX];
			if (Settings.bTransparentBackground)
			{
				const float InverseOpacity = Opacity > KINDA_SMALL_NUMBER ? 1.f / Opacity : 0.f;
				OutputColor.R = static_cast<uint8>(FMath::Clamp(PremultipliedRed * InverseOpacity, 0.f, 255.f));
				OutputColor.G = static_cast<uint8>(FMath::Clamp(PremultipliedGreen * InverseOpacity, 0.f, 255.f));
				OutputColor.B = static_cast<uint8>(FMath::Clamp(PremultipliedBlue * InverseOpacity, 0.f, 255.f));
				OutputColor.A = static_cast<uint8>(FMath::Clamp(Opacity * 255.f, 0.f, 255.f));
			}
			else
			{
				OutputColor.R = static_cast<uint8>(FMath::Clamp(PremultipliedRed + (BackgroundColor.R * (1.f - Opacity)), 0.f, 255.f));
				OutputColor.G = static_cast<uint8>(FMath::Clamp(PremultipliedGreen + (BackgroundColor.G * (1.f - Opacity)), 0.f, 255.f));
				OutputColor.B = static_cast<uint8>(FMath::Clamp(PremultipliedBlue + (BackgroundColor.B * (1.f - Opacity)), 0.f, 255.f));
				OutputColor.A = 255;
			}
		}
	}

	return true;
}

UTexture2D* FPortraitCapturer::SavePortraitTexture(const UPawnData* PawnData, const TArray<FColor>& Pixels, const FIntPoint& Size, const UPortraitStudioSettings& Settings, FString& OutError)
{
	FString FolderPath = Settings.OutputFolder.Path;
	FolderPath.TrimStartAndEndInline();
	while (FolderPath.EndsWith(TEXT("/")))
	{
		FolderPath.LeftChopInline(1);
	}
	if (FolderPath.IsEmpty())
	{
		FolderPath = TEXT("/Game/UI/Portraits");
	}

	const FString AssetName = Settings.AssetPrefix + PawnData->GetName();
	const FString PackageName = FolderPath / AssetName;

	FText InvalidNameReason;
	if (!FPackageName::IsValidLongPackageName(PackageName, false, &InvalidNameReason))
	{
		OutError = FString::Printf(TEXT("Invalid output path '%s': %s"), *PackageName, *InvalidNameReason.ToString());
		return nullptr;
	}

	// Reuse the existing texture so references to it (the PawnData, widgets) stay valid.
	const FString ObjectPath = FString::Printf(TEXT("%s.%s"), *PackageName, *AssetName);
	UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	const bool bIsNewAsset = (Texture == nullptr);

	UPackage* Package = bIsNewAsset ? CreatePackage(*PackageName) : Texture->GetOutermost();
	if (!Package)
	{
		OutError = FString::Printf(TEXT("Could not create the package '%s'."), *PackageName);
		return nullptr;
	}
	if (bIsNewAsset)
	{
		Texture = NewObject<UTexture2D>(Package, FName(*AssetName), RF_Public | RF_Standalone | RF_Transactional);
	}
	else
	{
		Texture->PreEditChange(nullptr);
	}

	Texture->Source.Init(Size.X, Size.Y, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
	Texture->SRGB = true;
	Texture->CompressionSettings = TC_EditorIcon;
	Texture->MipGenSettings = TMGS_NoMipmaps;
	Texture->LODGroup = TEXTUREGROUP_UI;
	Texture->NeverStream = true;
	Texture->AddressX = TA_Clamp;
	Texture->AddressY = TA_Clamp;
	Texture->UpdateResource();
	Texture->PostEditChange();
	Texture->MarkPackageDirty();

	if (bIsNewAsset)
	{
		FAssetRegistryModule::AssetCreated(Texture);
	}

	if (!UEditorLoadingAndSavingUtils::SavePackages({ Package }, false))
	{
		OutError = FString::Printf(TEXT("Could not save '%s' (read-only or not checked out?)."), *PackageName);
		return nullptr;
	}

	return Texture;
}

bool FPortraitCapturer::GeneratePortrait(UPawnData* PawnData, const UPortraitStudioSettings& Settings, FString& OutError)
{
	TArray<FColor> Pixels;
	FIntPoint Size;
	if (!RenderPortrait(PawnData, Settings, Pixels, Size, OutError))
	{
		return false;
	}

	UTexture2D* PortraitTexture = SavePortraitTexture(PawnData, Pixels, Size, Settings, OutError);
	if (!PortraitTexture)
	{
		return false;
	}

	if (Settings.bAssignToPawnData && PawnData->Portrait != PortraitTexture)
	{
		PawnData->Modify();
		PawnData->Portrait = PortraitTexture;
		PawnData->MarkPackageDirty();
		if (!UEditorLoadingAndSavingUtils::SavePackages({ PawnData->GetOutermost() }, false))
		{
			OutError = FString::Printf(TEXT("The texture was saved, but '%s' could not be saved."), *PawnData->GetName());
			return false;
		}
	}

	UE_LOG(LogPortraitStudio, Log, TEXT("Generated portrait for %s (%dx%d)."), *PawnData->GetName(), Size.X, Size.Y);
	return true;
}

UTexture2D* FPortraitCapturer::CreatePreviewTexture(const TArray<FColor>& Pixels, const FIntPoint& Size)
{
	if (Pixels.Num() != Size.X * Size.Y || Pixels.IsEmpty())
	{
		return nullptr;
	}

	UTexture2D* PreviewTexture = UTexture2D::CreateTransient(Size.X, Size.Y, PF_B8G8R8A8);
	if (!PreviewTexture || !PreviewTexture->GetPlatformData() || PreviewTexture->GetPlatformData()->Mips.IsEmpty())
	{
		return nullptr;
	}

	FTexture2DMipMap& TopMip = PreviewTexture->GetPlatformData()->Mips[0];
	void* MipData = TopMip.BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(MipData, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	TopMip.BulkData.Unlock();
	PreviewTexture->UpdateResource();
	return PreviewTexture;
}
