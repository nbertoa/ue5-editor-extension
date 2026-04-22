#pragma once

#include "SlateBasics.h"
#include "Widgets/SCompoundWidget.h"

/**
 * @class SAdvancedDeletionTab
 *
 * A Slate compound widget that provides an interactive asset browser for batch deletion operations.
 * Spawned as the content of the "AdvancedDeletion" nomad dock tab registered in FSuperManagerModule.
 *
 * Layout (top to bottom):
 *   1. Title text block — "Advanced Deletion"
 *   2. Filter bar — combo box for listing mode + help texts + current folder display
 *   3. Scrollable asset list — one row per asset with checkbox, class name, asset name, delete button
 *   4. Bottom button bar — Delete All (checked), Select All, Deselect All
 *
 * The widget owns two asset arrays:
 *   - AllAssetsData:      the full list loaded from the selected folder (never shrinks from filtering)
 *   - DisplayedAssetsData: the currently visible subset based on the active combo box filter
 *
 * Deletion is routed through FSuperManagerModule::DeleteAsset / DeleteAssets to centralise
 * ObjectTools calls and keep the Slate layer free of direct asset management logic.
 */
class SAdvancedDeletionTab : public SCompoundWidget
{
	SLATE_BEGIN_ARGS(SAdvancedDeletionTab) {}

		/** All assets under the folder selected in the Content Browser when the tab was opened. */
		SLATE_ARGUMENT(TArray<TSharedPtr<FAssetData>>, AssetsData)

		/** Path of the folder that was selected — displayed in the filter bar help text. */
		SLATE_ARGUMENT(FString, CurrentSelectedFolder)

	SLATE_END_ARGS()

public:
	/**
	 * Constructs the widget's Slate tree from the provided arguments.
	 * Called automatically by SNew(SAdvancedDeletionTab).
	 */
	void Construct(const FArguments& Args);

private:
	// ── Data ─────────────────────────────────────────────────────────────

	/** Master asset list — all assets in the folder. Used as the source for filtering. */
	TArray<TSharedPtr<FAssetData>> AllAssetsData;

	/** The subset of AllAssetsData currently rendered in the list view. */
	TArray<TSharedPtr<FAssetData>> DisplayedAssetsData;

	/** All SCheckBox widgets currently rendered in the list (one per displayed row). */
	TArray<TSharedRef<SCheckBox>> AssetCheckBoxes;

	/** Assets marked for deletion by the user (checked rows). */
	TArray<TSharedPtr<FAssetData>> AssetsDataToDelete;

	// ── Title ─────────────────────────────────────────────────────────────

#pragma region TitleTextBlock

	/** @return The "Advanced Deletion" title text block. */
	TSharedRef<STextBlock> ConstructTitleTextBlock();

	/** @return The EmbossedText font at size 30 for the title. */
	FSlateFontInfo GetTitleTextFont() const;

#pragma endregion TitleTextBlock

	// ── Asset List ────────────────────────────────────────────────────────

#pragma region AssetList

	/** @return A scroll box wrapping the asset list view. */
	TSharedRef<SScrollBox> ConstructAssetListScrollBox();

	/** @return A newly created SListView bound to DisplayedAssetsData. */
	TSharedRef<SListView<TSharedPtr<FAssetData>>> ConstructAssetListView();

	/**
	 * Clears AssetsDataToDelete and AssetCheckBoxes, then triggers a full list rebuild.
	 * Must be called after any change to DisplayedAssetsData.
	 */
	void RefreshAssetListView();

	/** The live list view widget — kept as a member so RefreshAssetListView() can call RebuildList(). */
	TSharedPtr<SListView<TSharedPtr<FAssetData>>> AssetListView;

	/**
	 * Called by SListView to generate a row widget for each item in DisplayedAssetsData.
	 *
	 * @param AssetDataToDisplay  The asset data for this row.
	 * @param OwnerTable          The parent table widget.
	 * @return                    A fully constructed table row widget.
	 */
	TSharedRef<ITableRow> OnGenerateRowForList(TSharedPtr<FAssetData> AssetDataToDisplay,
	                                           const TSharedRef<STableViewBase>& OwnerTable);

	/**
	 * Called when the user left-clicks a row. Syncs the Content Browser to the clicked asset's location.
	 *
	 * @param AssetData  The asset data of the clicked row.
	 */
	void OnRowWidgetMouseButtonClicked(TSharedPtr<FAssetData> AssetData);

#pragma endregion AssetList

	// ── Row Checkbox ──────────────────────────────────────────────────────

#pragma region AssetCheckbox

	/**
	 * Constructs the checkbox for a single list row and registers it in AssetCheckBoxes.
	 *
	 * @param AssetDataToDisplay  The asset this checkbox represents.
	 * @return                    The constructed SCheckBox widget.
	 */
	TSharedRef<SCheckBox> ConstructCheckBox(const TSharedPtr<FAssetData>& AssetDataToDisplay);

	/**
	 * Called when a row checkbox changes state.
	 * Adds the asset to AssetsDataToDelete on check; removes it on uncheck.
	 *
	 * @param NewState   The new checkbox state.
	 * @param AssetData  The asset represented by this checkbox.
	 */
	void OnCheckBoxStateChanged(ECheckBoxState NewState, TSharedPtr<FAssetData> AssetData);

#pragma endregion AssetCheckbox

	// ── Row Text ──────────────────────────────────────────────────────────

#pragma region AssetText

	/**
	 * Constructs a styled text block for use in a row widget.
	 *
	 * @param TextContent  The string to display.
	 * @param FontToUse    The Slate font to apply.
	 * @return             The constructed STextBlock.
	 */
	TSharedRef<STextBlock> ConstructTextForRowWidget(const FString& TextContent,
	                                                 const FSlateFontInfo& FontToUse);

	/** @return The asset's class name as a display string. */
	FString GetAssetClassName(const TSharedPtr<FAssetData>& AssetData) const;

	/** @return The asset's name as a display string. */
	FString GetAssetName(const TSharedPtr<FAssetData>& AssetData) const;

	/** @return EmbossedText font at size 10 for the class name column. */
	FSlateFontInfo GetAssetClassNameFont() const;

	/** @return EmbossedText font at size 15 for the asset name column. */
	FSlateFontInfo GetAssetNameFont() const;

	/** @return The base EmbossedText font from FCoreStyle. */
	FSlateFontInfo GetEmbossedTextFont() const;

#pragma endregion AssetText

	// ── Row Delete Button ─────────────────────────────────────────────────

#pragma region DeleteButton

	/**
	 * Constructs the per-row "Delete" button.
	 *
	 * @param AssetData  The asset this button will delete when clicked.
	 * @return           The constructed SButton.
	 */
	TSharedRef<SButton> ConstructButtonForRowWidget(const TSharedPtr<FAssetData>& AssetData);

	/**
	 * Handles a click on a per-row Delete button.
	 * Routes deletion through FSuperManagerModule::DeleteAsset() and refreshes the list.
	 *
	 * @param ClickedAssetData  The asset to delete.
	 * @return                  FReply::Handled()
	 */
	FReply OnDeleteButtonClicked(TSharedPtr<FAssetData> ClickedAssetData);

#pragma endregion DeleteButton

	// ── Bottom Buttons ────────────────────────────────────────────────────

#pragma region BottomButtons

	/** @return The "Delete All" button (deletes all checked assets). */
	TSharedRef<SButton> ConstructDeleteAllButton();
	FReply OnDeleteAllButtonClicked();

	/** @return The "Select All" button (checks all visible rows). */
	TSharedRef<SButton> ConstructSelectAllButton();
	FReply OnSelectAllButtonClicked();

	/** @return The "Deselect All" button (unchecks all visible rows). */
	TSharedRef<SButton> ConstructDeselectAllButton();
	FReply OnDeselectAllButtonClicked();

	/** @return A horizontal box containing all three bottom buttons. */
	TSharedRef<SHorizontalBox> ConstructBottomButtons();

	/**
	 * Constructs a centered text block for use inside a bottom button.
	 *
	 * @param Text  The button label text.
	 * @return      The styled STextBlock.
	 */
	TSharedRef<STextBlock> ConstructTextForTabButtons(const FString& Text);

#pragma endregion BottomButtons

	// ── Combo Box ─────────────────────────────────────────────────────────

#pragma region ComboBox

	/** @return The filter combo box widget. */
	TSharedRef<SComboBox<TSharedPtr<FString>>> ConstructComboBox();

	/** Populates ComboBoxSourceItems with the three filter mode strings. */
	void InitComboBoxSourceItems();

	/** Source items for the combo box: "List All", "List Unused", "List Assets With The Same Name". */
	TArray<TSharedPtr<FString>> ComboBoxSourceItems;

	/**
	 * Called by the combo box to generate a widget for each source item in the dropdown.
	 *
	 * @param SourceItem  The string item to render.
	 * @return            A text block showing the item string.
	 */
	TSharedRef<SWidget> OnGenerateComboContent(TSharedPtr<FString> SourceItem);

	/**
	 * Called when the user picks a different filter mode.
	 * Updates DisplayedAssetsData and refreshes the list.
	 *
	 * @param SelectedOption  The newly selected filter string.
	 * @param SelectInfo      How the selection was made (mouse click, keyboard, etc.).
	 */
	void OnComboSelectionChanged(TSharedPtr<FString> SelectedOption, ESelectInfo::Type SelectInfo);

	/** Displays the currently selected combo option in the collapsed box. */
	TSharedPtr<STextBlock> ComboDisplayTextBlock;

	/**
	 * Constructs a wrapped, justified help text block for the filter bar.
	 *
	 * @param Text          The help string to display.
	 * @param TextJustify   Text alignment within the block.
	 * @return              The constructed STextBlock.
	 */
	TSharedRef<STextBlock> ConstructComboHelpText(const FString& Text,
	                                              ETextJustify::Type TextJustify);

#pragma endregion ComboBox
};
