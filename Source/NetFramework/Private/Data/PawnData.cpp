// Fill out your copyright notice in the Description page of Project Settings.


#include "Data/PawnData.h"

void UPawnData::GetPreviewAssetPaths(TArray<FSoftObjectPath>& OutPaths) const
{
	for (const FPawnPreviewPart& Part : PreviewParts)
	{
		if (!Part.Mesh.IsNull())
		{
			OutPaths.AddUnique(Part.Mesh.ToSoftObjectPath());
		}
		for (const TSoftObjectPtr<UMaterialInterface>& Mat : Part.MaterialOverrides)
		{
			if (!Mat.IsNull())
			{
				OutPaths.AddUnique(Mat.ToSoftObjectPath());
			}
		}
	}
	if (!IdleAnimation.IsNull())
	{
		OutPaths.AddUnique(IdleAnimation.ToSoftObjectPath());
	}
}
