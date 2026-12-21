#include "SPortraitStudioPanel.h"

#include "PortraitCapturer.h"
#include "PortraitStudioSettings.h"
#include "Data/PawnData.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "IDetailsView.h"
#include "Misc/ScopedSlowTask.h"
#include "PropertyEditorModule.h"
#include "Styling/AppStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "PortraitStudioPanel"

void SPortraitStudioPanel::Construct(const FArguments& InArgs)
{
	PreviewBrush.DrawAs = ESlateBrushDrawType::Image;
	PreviewBrush.ImageSize = FVector2D(256.f, 256.f);

	FPropertyEditorModule& PropertyEditorModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
	FDetailsViewArgs DetailsViewArgs;
	DetailsViewArgs.bAllowSearch = false;
	DetailsViewArgs.bShowOptions = false;
	DetailsViewArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	SettingsView = PropertyEditorModule.CreateDetailView(DetailsViewArgs);
	SettingsView->SetObject(GetMutableDefault<UPortraitStudioSettings>());
	SettingsView->OnFinishedChangingProperties().AddSP(this, &SPortraitStudioPanel::HandleSettingsChanged);

	ChildSlot
	[
		SNew(SSplitter)
		+ SSplitter::Slot()
		.Value(0.4f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(4.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(0.f, 0.f, 4.f, 0.f)
				[
					SNew(SButton)
					.Text(LOCTEXT("Refresh", "Refresh list"))
					.OnClicked(this, &SPortraitStudioPanel::HandleRefreshClicked)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(0.f, 0.f, 4.f, 0.f)
				[
					SNew(SButton)
					.Text(LOCTEXT("Preview", "Preview selected"))
					.ToolTipText(LOCTEXT("PreviewTip", "Renders the first selected character without saving anything."))
					.OnClicked(this, &SPortraitStudioPanel::HandlePreviewClicked)
				]
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.f)
			.Padding(4.f)
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
				[
					SAssignNew(PawnDataListView, SListView<FPawnDataItem>)
					.ListItemsSource(&PawnDataItems)
					.SelectionMode(ESelectionMode::Multi)
					.OnGenerateRow(this, &SPortraitStudioPanel::HandleGenerateRow)
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(4.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.FillWidth(1.f)
				.Padding(0.f, 0.f, 4.f, 0.f)
				[
					SNew(SButton)
					.HAlign(HAlign_Center)
					.Text(LOCTEXT("GenerateSelected", "Generate selected"))
					.OnClicked(this, &SPortraitStudioPanel::HandleGenerateSelectedClicked)
				]
				+ SHorizontalBox::Slot()
				.FillWidth(1.f)
				[
					SNew(SButton)
					.HAlign(HAlign_Center)
					.Text(LOCTEXT("GenerateAll", "Generate all"))
					.OnClicked(this, &SPortraitStudioPanel::HandleGenerateAllClicked)
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(8.f, 2.f, 8.f, 6.f)
			[
				SAssignNew(StatusTextBlock, STextBlock)
				.AutoWrapText(true)
				.Text(LOCTEXT("StatusReady", "Ready."))
			]
		]
		+ SSplitter::Slot()
		.Value(0.6f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Padding(8.f)
			[
				SNew(SBorder)
				.BorderImage(FAppStyle::GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.08f, 0.08f, 0.08f, 1.f))
				.Padding(2.f)
				[
					SNew(SBox)
					.WidthOverride(256.f)
					.HeightOverride(256.f)
					[
						SNew(SImage)
						.Image(&PreviewBrush)
					]
				]
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.f)
			[
				SettingsView.ToSharedRef()
			]
		]
	];

	RefreshPawnDataList();
}

void SPortraitStudioPanel::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(PreviewTexture);
}

TSharedRef<ITableRow> SPortraitStudioPanel::HandleGenerateRow(FPawnDataItem Item, const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<FPawnDataItem>, OwnerTable)
		.Padding(FMargin(6.f, 3.f))
		[
			SNew(STextBlock)
			.Text(FText::FromName(Item->AssetName))
			.ToolTipText(FText::FromString(Item->GetObjectPathString()))
		];
}

FReply SPortraitStudioPanel::HandleRefreshClicked()
{
	RefreshPawnDataList();
	return FReply::Handled();
}

FReply SPortraitStudioPanel::HandlePreviewClicked()
{
	const TArray<FPawnDataItem> SelectedItems = PawnDataListView->GetSelectedItems();
	if (SelectedItems.IsEmpty())
	{
		SetStatus(LOCTEXT("NothingSelected", "Select a character in the list first."));
		return FReply::Handled();
	}

	UPawnData* PawnData = Cast<UPawnData>(SelectedItems[0]->GetAsset());
	TArray<FColor> Pixels;
	FIntPoint Size;
	FString ErrorMessage;
	if (!FPortraitCapturer::RenderPortrait(PawnData, *GetDefault<UPortraitStudioSettings>(), Pixels, Size, ErrorMessage))
	{
		SetStatus(FText::FromString(ErrorMessage));
		return FReply::Handled();
	}

	PreviewTexture = FPortraitCapturer::CreatePreviewTexture(Pixels, Size);
	PreviewBrush.SetResourceObject(PreviewTexture);
	SetStatus(FText::Format(LOCTEXT("PreviewDone", "Preview rendered: {0}"), FText::FromName(SelectedItems[0]->AssetName)));
	return FReply::Handled();
}

FReply SPortraitStudioPanel::HandleGenerateSelectedClicked()
{
	GeneratePortraits(PawnDataListView->GetSelectedItems());
	return FReply::Handled();
}

FReply SPortraitStudioPanel::HandleGenerateAllClicked()
{
	GeneratePortraits(PawnDataItems);
	return FReply::Handled();
}

void SPortraitStudioPanel::HandleSettingsChanged(const FPropertyChangedEvent& PropertyChangedEvent)
{
	GetMutableDefault<UPortraitStudioSettings>()->SaveConfig();
}

void SPortraitStudioPanel::RefreshPawnDataList()
{
	PawnDataItems.Reset();

	TArray<FAssetData> FoundAssets;
	FAssetRegistryModule::GetRegistry().GetAssetsByClass(UPawnData::StaticClass()->GetClassPathName(), FoundAssets, true);
	FoundAssets.Sort([](const FAssetData& First, const FAssetData& Second)
	{
		return First.AssetName.LexicalLess(Second.AssetName);
	});

	for (const FAssetData& FoundAsset : FoundAssets)
	{
		PawnDataItems.Add(MakeShared<FAssetData>(FoundAsset));
	}

	if (PawnDataListView.IsValid())
	{
		PawnDataListView->RequestListRefresh();
	}
	SetStatus(FText::Format(LOCTEXT("ListRefreshed", "{0} character(s) found."), FText::AsNumber(PawnDataItems.Num())));
}

void SPortraitStudioPanel::GeneratePortraits(const TArray<FPawnDataItem>& Items)
{
	if (Items.IsEmpty())
	{
		SetStatus(LOCTEXT("NothingToGenerate", "Nothing to generate: select at least one character."));
		return;
	}

	const UPortraitStudioSettings& Settings = *GetDefault<UPortraitStudioSettings>();

	FScopedSlowTask SlowTask(static_cast<float>(Items.Num()), LOCTEXT("Generating", "Generating portraits..."));
	SlowTask.MakeDialog(true);

	int32 SuccessCount = 0;
	TArray<FString> Failures;
	for (const FPawnDataItem& Item : Items)
	{
		if (SlowTask.ShouldCancel())
		{
			break;
		}
		SlowTask.EnterProgressFrame(1.f, FText::FromName(Item->AssetName));

		FString ErrorMessage;
		if (FPortraitCapturer::GeneratePortrait(Cast<UPawnData>(Item->GetAsset()), Settings, ErrorMessage))
		{
			++SuccessCount;
		}
		else
		{
			UE_LOG(LogPortraitStudio, Warning, TEXT("%s"), *ErrorMessage);
			Failures.Add(ErrorMessage);
		}
	}

	FString Summary = FString::Printf(TEXT("Generated %d of %d portrait(s)."), SuccessCount, Items.Num());
	if (!Failures.IsEmpty())
	{
		Summary += TEXT(" Failed: ") + FString::Join(Failures, TEXT(" | "));
	}
	SetStatus(FText::FromString(Summary));
}

void SPortraitStudioPanel::SetStatus(const FText& StatusMessage)
{
	if (StatusTextBlock.IsValid())
	{
		StatusTextBlock->SetText(StatusMessage);
	}
}

#undef LOCTEXT_NAMESPACE
