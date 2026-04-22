#pragma once

#include "ISceneOutlinerColumn.h"

/**
 * @class FOutlinerSelectionLockColumn
 *
 * A custom column for the Scene Outliner that displays a per-actor selection lock toggle button.
 *
 * Architecture note: ISceneOutlinerColumn is a non-UObject interface, so this class is a plain
 * C++ struct (F-prefix). It does not participate in Unreal's garbage collection.
 *
 * The column renders a 24 px wide icon in the header row (showing the lock icon) and a
 * toggle-button SCheckBox in each actor row. The checkbox state reflects whether the actor
 * carries the "Locked" tag, and toggling it calls back into FSuperManagerModule to apply
 * or remove that tag — keeping all lock logic centralised in the module.
 *
 * The column is registered in FSuperManagerModule::InitSceneOutlinerColumnExtension() and
 * unregistered in UnregisterSceneOutlinerColumnExtension().
 */
class FOutlinerSelectionLockColumn : public ISceneOutlinerColumn
{
public:
	/**
	 * Constructor — receives a reference to the owning Scene Outliner, which can be stored
	 * if the column needs to trigger outliner refreshes directly.
	 *
	 * @param SceneOutliner  The Scene Outliner instance that owns this column.
	 */
	explicit FOutlinerSelectionLockColumn(ISceneOutliner& SceneOutliner);

	// ~ ISceneOutlinerColumn interface
	virtual FName GetColumnID() override;
	virtual SHeaderRow::FColumn::FArguments ConstructHeaderRowColumn() override;
	virtual const TSharedRef<SWidget> ConstructRowWidget(FSceneOutlinerTreeItemRef TreeItem,
	                                                     const STableRow<FSceneOutlinerTreeItemPtr>& Row) override;
	// ~ End ISceneOutlinerColumn interface

	/**
	 * Returns the static column identifier used to register and look up this column type.
	 * Separate from GetColumnID() so it can be called without an instance (used in
	 * SceneOutlinerModule.RegisterDefaultColumnType<FOutlinerSelectionLockColumn>(...)).
	 *
	 * @return FName("SelectionLock")
	 */
	static FName GetID();

private:
	/**
	 * Called when the user clicks the toggle button in a row widget.
	 * Routes the lock/unlock action through FSuperManagerModule::ProcessLockingForOutliner().
	 *
	 * @param NewState            The new checkbox state after the click.
	 * @param CorrespondingActor  Weak pointer to the actor represented by this row.
	 *                            Using TWeakObjectPtr guards against the actor being destroyed
	 *                            while the outliner row still exists.
	 */
	void OnRowWidgetCheckStateChanged(ECheckBoxState NewState,
	                                  TWeakObjectPtr<AActor> CorrespondingActor);
};
