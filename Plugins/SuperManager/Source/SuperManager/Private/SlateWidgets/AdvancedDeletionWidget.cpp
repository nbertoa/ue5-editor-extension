#include "SlateWidgets/AdvancedDeletionWidget.h"

#include "SuperManager.h"
#include "Utils/SuperManagerUtils.h"

// Filter mode strings — defined as constants to avoid magic string comparisons
// scattered across OnComboSelectionChanged and InitComboBoxSourceItems.
static const FString FilterListAll      = TEXT("List All Assets");
static const FString FilterListUnused   = TEXT("List Unused Assets");
static const FString FilterListSameName = TEXT("List Assets With The Same Name");

// ─── Construct ────────────────────────────────────────────────────────────────

void SAdvancedDeletionTab::Construct(const FArguments& Args)
{
	bCanSupportFocus = true;

	AllAssetsData      = Args._AssetsData;
	DisplayedAssetsData = AllAssetsData;

	InitComboBoxSourceItems();

	ChildSlot
	[
		SNew(SVerticalBox)

		// ── Row 1: Title ───────────────────────────────────────────────
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			ConstructTitleTextBlock()
		]

		// ── Row 2: Filter bar (combo + help texts + folder display) ────
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SHorizontalBox)

			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				ConstructComboBox()
			]

			// Center help text — explains row click behaviour.
			+ SHorizontalBox::Slot()
			.FillWidth(0.6f)
			[
				ConstructComboHelpText(
					TEXT("Specify the listing condition in the drop down. "
					     "Left mouse click to go to where asset is located"),
					ETextJustify::Center)
			]

			// Right help text — shows the folder path that was selected.
			+ SHorizontalBox::Slot()
			.FillWidth(0.1f)
			[
				ConstructComboHelpText(
					TEXT("Current Folder:\n") + Args._CurrentSelectedFolder,
					ETextJustify::Right)
			]
		]

		// ── Row 3: Scrollable asset list ───────────────────────────────
		+ SVerticalBox::Slot()
		.VAlign(VAlign_Fill)
		[
			ConstructAssetListScrollBox()
		]

		// ── Row 4: Bottom action buttons ───────────────────────────────
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			ConstructBottomButtons()
		]
	];
}

// ─── Title ────────────────────────────────────────────────────────────────────

#pragma region TitleTextBlock

TSharedRef<STextBlock> SAdvancedDeletionTab::ConstructTitleTextBlock()
{
	return SNew(STextBlock)
		.Text(FText::FromString(TEXT("Advanced Deletion")))
		.Font(GetTitleTextFont())
		.Justification(ETextJustify::Center)
		.ColorAndOpacity(FColor::White);
}

FSlateFontInfo SAdvancedDeletionTab::GetTitleTextFont() const
{
	FSlateFontInfo Font = FCoreStyle::Get().GetFontStyle(FName("EmbossedText"));
	Font.Size = 30;
	return Font;
}

#pragma endregion TitleTextBlock

// ─── Asset List ───────────────────────────────────────────────────────────────

#pragma region AssetList

TSharedRef<SScrollBox> SAdvancedDeletionTab::ConstructAssetListScrollBox()
{
	return SNew(SScrollBox)
		+ SScrollBox::Slot()
		[
			ConstructAssetListView()
		];
}

TSharedRef<SListView<TSharedPtr<FAssetData>>> SAdvancedDeletionTab::ConstructAssetListView()
{
	// Guard: this should only be called once during Construct().
	check(!AssetListView.IsValid());

	AssetListView = SNew(SListView<TSharedPtr<FAssetData>>)
		.ItemHeight(24.0f)
		.ListItemsSource(&DisplayedAssetsData)
		.OnGenerateRow(this, &SAdvancedDeletionTab::OnGenerateRowForList)
		.OnMouseButtonClick(this, &SAdvancedDeletionTab::OnRowWidgetMouseButtonClicked);

	return AssetListView.ToSharedRef();
}

void SAdvancedDeletionTab::RefreshAssetListView()
{
	if (!ensureMsgf(AssetListView.IsValid(),
	                TEXT("SAdvancedDeletionTab::RefreshAssetListView — AssetListView is null.")))
	{
		return;
	}

	// Clear selection and checkbox state — they will be reconstructed by RebuildList().
	AssetsDataToDelete.Empty();
	AssetCheckBoxes.Empty();
	AssetListView->RebuildList();
}

TSharedRef<ITableRow>
SAdvancedDeletionTab::OnGenerateRowForList(TSharedPtr<FAssetData> AssetDataToDisplay,
                                           const TSharedRef<STableViewBase>& OwnerTable)
{
	if (!AssetDataToDisplay.IsValid())
	{
		// Return an empty row rather than crashing — the list may briefly contain stale entries.
		return SNew(STableRow<TSharedPtr<FAssetData>>, OwnerTable);
	}

	return SNew(STableRow<TSharedPtr<FAssetData>>, OwnerTable)
		.Padding(FMargin(5.0f))
		[
			SNew(SHorizontalBox)

			// ── Col 1: Selection checkbox ──────────────────────────────
			+ SHorizontalBox::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Center)
			.FillWidth(0.05f)
			[
				ConstructCheckBox(AssetDataToDisplay)
			]

			// ── Col 2: Asset class name ────────────────────────────────
			+ SHorizontalBox::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Fill)
			.FillWidth(0.5f)
			[
				ConstructTextForRowWidget(GetAssetClassName(AssetDataToDisplay),
				                          GetAssetClassNameFont())
			]

			// ── Col 3: Asset name ──────────────────────────────────────
			+ SHorizontalBox::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Fill)
			[
				ConstructTextForRowWidget(GetAssetName(AssetDataToDisplay),
				                          GetAssetNameFont())
			]

			// ── Col 4: Per-row delete button ───────────────────────────
			+ SHorizontalBox::Slot()
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Fill)
			[
				ConstructButtonForRowWidget(AssetDataToDisplay)
			]
		];
}

void SAdvancedDeletionTab::OnRowWidgetMouseButtonClicked(TSharedPtr<FAssetData> AssetData)
{
	if (!AssetData.IsValid())
	{
		return;
	}

	// Sync the Content Browser so the user can inspect the asset's location directly.
	FSuperManagerModule& SuperManagerModule =
		FModuleManager::LoadModuleChecked<FSuperManagerModule>(TEXT("SuperManager"));
	SuperManagerModule.SyncContentBrowser(AssetData->ObjectPath.ToString());
}

#pragma endregion AssetList

// ─── Row Checkbox ─────────────────────────────────────────────────────────────

#pragma region AssetCheckbox

TSharedRef<SCheckBox> SAdvancedDeletionTab::ConstructCheckBox(const TSharedPtr<FAssetData>& AssetDataToDisplay)
{
	TSharedRef<SCheckBox> CheckBox =
		SNew(SCheckBox)
		.Type(ESlateCheckBoxType::CheckBox)
		.OnCheckStateChanged(this, &SAdvancedDeletionTab::OnCheckBoxStateChanged, AssetDataToDisplay)
		.Visibility(EVisibility::Visible);

	AssetCheckBoxes.Add(CheckBox);
	return CheckBox;
}

void SAdvancedDeletionTab::OnCheckBoxStateChanged(ECheckBoxState NewState,
                                                  TSharedPtr<FAssetData> AssetData)
{
	switch (NewState)
	{
	case ECheckBoxState::Checked:
		// The asset should not already be in the list when we're adding it.
		checkf(!AssetsDataToDelete.Contains(AssetData),
		       TEXT("SAdvancedDeletionTab: Asset added to deletion list twice."));
		AssetsDataToDelete.Add(AssetData);
		break;

	case ECheckBoxState::Unchecked:
		checkf(AssetsDataToDelete.Contains(AssetData),
		       TEXT("SAdvancedDeletionTab: Asset removed from deletion list but was not present."));
		AssetsDataToDelete.Remove(AssetData);
		break;

	case ECheckBoxState::Undetermined:
		break;

	default:
		break;
	}
}

#pragma endregion AssetCheckbox

// ─── Row Text ─────────────────────────────────────────────────────────────────

#pragma region AssetText

TSharedRef<STextBlock>
SAdvancedDeletionTab::ConstructTextForRowWidget(const FString& TextContent,
                                                const FSlateFontInfo& FontToUse)
{
	return SNew(STextBlock)
		.Text(FText::FromString(TextContent))
		.Font(FontToUse)
		.ColorAndOpacity(FColor::White);
}

FString SAdvancedDeletionTab::GetAssetClassName(const TSharedPtr<FAssetData>& AssetData) const
{
	check(AssetData.IsValid());
	return AssetData->AssetClass.ToString();
}

FString SAdvancedDeletionTab::GetAssetName(const TSharedPtr<FAssetData>& AssetData) const
{
	check(AssetData.IsValid());
	return AssetData->AssetName.ToString();
}

FSlateFontInfo SAdvancedDeletionTab::GetAssetClassNameFont() const
{
	FSlateFontInfo Font = GetEmbossedTextFont();
	Font.Size = 10;
	return Font;
}

FSlateFontInfo SAdvancedDeletionTab::GetAssetNameFont() const
{
	FSlateFontInfo Font = GetEmbossedTextFont();
	Font.Size = 15;
	return Font;
}

FSlateFontInfo SAdvancedDeletionTab::GetEmbossedTextFont() const
{
	// Original code had a typo: GetEmboseedTextFont (missing 's').
	// Corrected here and in the header.
	return FCoreStyle::Get().GetFontStyle(FName("EmbossedText"));
}

#pragma endregion AssetText

// ─── Row Delete Button ────────────────────────────────────────────────────────

#pragma region DeleteButton

TSharedRef<SButton>
SAdvancedDeletionTab::ConstructButtonForRowWidget(const TSharedPtr<FAssetData>& AssetData)
{
	return SNew(SButton)
		.Text(FText::FromString(TEXT("Delete")))
		.OnClicked(this, &SAdvancedDeletionTab::OnDeleteButtonClicked, AssetData);
}

FReply SAdvancedDeletionTab::OnDeleteButtonClicked(TSharedPtr<FAssetData> ClickedAssetData)
{
	if (!ClickedAssetData.IsValid())
	{
		return FReply::Handled();
	}

	FSuperManagerModule& SuperManagerModule =
		FModuleManager::LoadModuleChecked<FSuperManagerModule>(TEXT("SuperManager"));

	const bool bDeleted = SuperManagerModule.DeleteAsset(*ClickedAssetData.Get());
	if (bDeleted)
	{
		AllAssetsData.Remove(ClickedAssetData);
		DisplayedAssetsData.Remove(ClickedAssetData);
		RefreshAssetListView();
	}

	return FReply::Handled();
}

#pragma endregion DeleteButton

// ─── Bottom Buttons ───────────────────────────────────────────────────────────

#pragma region BottomButtons

TSharedRef<SButton> SAdvancedDeletionTab::ConstructDeleteAllButton()
{
	TSharedRef<SButton> Button =
		SNew(SButton)
		.ContentPadding(FMargin(5.0f))
		.OnClicked(this, &SAdvancedDeletionTab::OnDeleteAllButtonClicked);

	Button->SetContent(ConstructTextForTabButtons(TEXT("Delete All")));
	return Button;
}

FReply SAdvancedDeletionTab::OnDeleteAllButtonClicked()
{
	if (AssetsDataToDelete.IsEmpty())
	{
		SuperManagerUtils::ShowOkMsgDialog(TEXT("No assets are currently checked for deletion."));
		return FReply::Handled();
	}

	TArray<FAssetData> AssetsToDelete;
	for (const TSharedPtr<FAssetData>& Data : AssetsDataToDelete)
	{
		if (Data.IsValid())
		{
			AssetsToDelete.Add(*Data.Get());
		}
	}

	FSuperManagerModule& SuperManagerModule =
		FModuleManager::LoadModuleChecked<FSuperManagerModule>(TEXT("SuperManager"));

	const bool bSucceeded = SuperManagerModule.DeleteAssets(AssetsToDelete);
	if (bSucceeded)
	{
		for (const TSharedPtr<FAssetData>& DeletedData : AssetsDataToDelete)
		{
			AllAssetsData.Remove(DeletedData);
			DisplayedAssetsData.Remove(DeletedData);
		}

		RefreshAssetListView();
	}

	return FReply::Handled();
}

TSharedRef<SButton> SAdvancedDeletionTab::ConstructSelectAllButton()
{
	TSharedRef<SButton> Button =
		SNew(SButton)
		.ContentPadding(FMargin(5.0f))
		.OnClicked(this, &SAdvancedDeletionTab::OnSelectAllButtonClicked);

	Button->SetContent(ConstructTextForTabButtons(TEXT("Select All")));
	return Button;
}

FReply SAdvancedDeletionTab::OnSelectAllButtonClicked()
{
	for (const TSharedRef<SCheckBox>& CheckBox : AssetCheckBoxes)
	{
		if (!CheckBox->IsChecked())
		{
			CheckBox->ToggleCheckedState();
		}
	}

	return FReply::Handled();
}

TSharedRef<SButton> SAdvancedDeletionTab::ConstructDeselectAllButton()
{
	TSharedRef<SButton> Button =
		SNew(SButton)
		.ContentPadding(FMargin(5.0f))
		.OnClicked(this, &SAdvancedDeletionTab::OnDeselectAllButtonClicked);

	Button->SetContent(ConstructTextForTabButtons(TEXT("Deselect All")));
	return Button;
}

FReply SAdvancedDeletionTab::OnDeselectAllButtonClicked()
{
	for (const TSharedRef<SCheckBox>& CheckBox : AssetCheckBoxes)
	{
		if (CheckBox->IsChecked())
		{
			CheckBox->ToggleCheckedState();
		}
	}

	return FReply::Handled();
}

TSharedRef<SHorizontalBox> SAdvancedDeletionTab::ConstructBottomButtons()
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(10.0f).Padding(5.0f) [ ConstructDeleteAllButton()   ]
		+ SHorizontalBox::Slot().FillWidth(10.0f).Padding(5.0f) [ ConstructSelectAllButton()   ]
		+ SHorizontalBox::Slot().FillWidth(10.0f).Padding(5.0f) [ ConstructDeselectAllButton() ];
}

TSharedRef<STextBlock> SAdvancedDeletionTab::ConstructTextForTabButtons(const FString& Text)
{
	FSlateFontInfo Font = GetEmbossedTextFont();
	Font.Size = 15;

	return SNew(STextBlock)
		.Text(FText::FromString(Text))
		.Font(Font)
		.Justification(ETextJustify::Center);
}

#pragma endregion BottomButtons

// ─── Combo Box ────────────────────────────────────────────────────────────────

#pragma region ComboBox

TSharedRef<SComboBox<TSharedPtr<FString>>> SAdvancedDeletionTab::ConstructComboBox()
{
	return SNew(SComboBox<TSharedPtr<FString>>)
		.OptionsSource(&ComboBoxSourceItems)
		.OnGenerateWidget(this, &SAdvancedDeletionTab::OnGenerateComboContent)
		.OnSelectionChanged(this, &SAdvancedDeletionTab::OnComboSelectionChanged)
		[
			SAssignNew(ComboDisplayTextBlock, STextBlock)
				.Text(FText::FromString(TEXT("List Assets Options")))
		];
}

void SAdvancedDeletionTab::InitComboBoxSourceItems()
{
	ComboBoxSourceItems.Add(MakeShared<FString>(FilterListAll));
	ComboBoxSourceItems.Add(MakeShared<FString>(FilterListUnused));
	ComboBoxSourceItems.Add(MakeShared<FString>(FilterListSameName));
}

TSharedRef<SWidget> SAdvancedDeletionTab::OnGenerateComboContent(TSharedPtr<FString> SourceItem)
{
	return SNew(STextBlock)
		.Text(FText::FromString(*SourceItem.Get()));
}

void SAdvancedDeletionTab::OnComboSelectionChanged(TSharedPtr<FString> SelectedOption,
                                                   ESelectInfo::Type SelectInfo)
{
	if (!SelectedOption.IsValid())
	{
		return;
	}

	ComboDisplayTextBlock->SetText(FText::FromString(*SelectedOption.Get()));

	FSuperManagerModule& SuperManagerModule =
		FModuleManager::LoadModuleChecked<FSuperManagerModule>(TEXT("SuperManager"));

	const FString& Selection = *SelectedOption.Get();

	if (Selection == FilterListAll)
	{
		// Reset to the full unfiltered list.
		DisplayedAssetsData = AllAssetsData;
	}
	else if (Selection == FilterListUnused)
	{
		// Delegate filtering to the module — it has access to the asset registry.
		SuperManagerModule.FillUnusedAssets(AllAssetsData, DisplayedAssetsData);
	}
	else if (Selection == FilterListSameName)
	{
		SuperManagerModule.FillSameNameAssets(AllAssetsData, DisplayedAssetsData);
	}

	RefreshAssetListView();
}

TSharedRef<STextBlock>
SAdvancedDeletionTab::ConstructComboHelpText(const FString& Text,
                                             const ETextJustify::Type TextJustify)
{
	return SNew(STextBlock)
		.Text(FText::FromString(Text))
		.Justification(TextJustify)
		.AutoWrapText(true);
}

#pragma endregion ComboBox
