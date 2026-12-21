#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetData.h"
#include "Styling/SlateBrush.h"
#include "UObject/GCObject.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"

class IDetailsView;
class ITableRow;
class STableViewBase;
class STextBlock;
class UTexture2D;
struct FPropertyChangedEvent;

/**
 * Main panel of the Portrait Studio: list of all UPawnData assets, preview of the last render,
 * generation buttons and the plugin settings.
 */
class SPortraitStudioPanel : public SCompoundWidget, public FGCObject
{
public:
	SLATE_BEGIN_ARGS(SPortraitStudioPanel) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	// FGCObject
	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
	virtual FString GetReferencerName() const override { return TEXT("SPortraitStudioPanel"); }

private:
	using FPawnDataItem = TSharedPtr<FAssetData>;

	TSharedRef<ITableRow> HandleGenerateRow(FPawnDataItem Item, const TSharedRef<STableViewBase>& OwnerTable);
	FReply HandleRefreshClicked();
	FReply HandlePreviewClicked();
	FReply HandleGenerateSelectedClicked();
	FReply HandleGenerateAllClicked();
	void HandleSettingsChanged(const FPropertyChangedEvent& PropertyChangedEvent);

	void RefreshPawnDataList();
	void GeneratePortraits(const TArray<FPawnDataItem>& Items);
	void SetStatus(const FText& StatusMessage);

	TArray<FPawnDataItem> PawnDataItems;
	TSharedPtr<SListView<FPawnDataItem>> PawnDataListView;
	TSharedPtr<IDetailsView> SettingsView;
	TSharedPtr<STextBlock> StatusTextBlock;

	// Transient texture shown in the preview area. Kept alive through AddReferencedObjects.
	TObjectPtr<UTexture2D> PreviewTexture;
	FSlateBrush PreviewBrush;
};
