#pragma once

#include "Styling/SlateStyle.h"

/**
 * @class FSuperManagerStyle
 *
 * Manages the Slate style set for all custom icons and widget styles used by the SuperManager plugin.
 *
 * Architecture note: This is a pure static class (no instances) that owns a single
 * TSharedPtr<FSlateStyleSet>. The style set is registered with FSlateStyleRegistry on
 * InitializeIcons() and unregistered on ShutDown(), mirroring Unreal's own plugin style lifecycle.
 *
 * Each FName property identifies a specific brush or widget style within the style set.
 * They follow Unreal's dot-separated naming convention: "System.ActionName".
 */
class FSuperManagerStyle
{
public:
	/**
	 * Initializes and registers all custom icons with FSlateStyleRegistry.
	 * Must be called during FSuperManagerModule::StartupModule().
	 */
	static void InitializeIcons();

	/**
	 * Unregisters and destroys the style set.
	 * Must be called during FSuperManagerModule::ShutdownModule().
	 */
	static void ShutDown();

	/** @return The name used to look up this style set in FSlateStyleRegistry. */
	static const FName& GetStyleSetName()                   { return StyleSetName; }

	/** @return A shared ref to the underlying FSlateStyleSet (for direct brush lookups). */
	static TSharedRef<FSlateStyleSet> GetSlateStyleSet()    { return SlateStyleSet.ToSharedRef(); }

	/** @return Style property name for the "Delete Unused Assets" content browser menu icon. */
	static const FName& GetDeleteUnusedAssetsPropertyName() { return DeleteUnusedAssetsPropertyName; }

	/** @return Style property name for the "Delete Empty Folders" content browser menu icon. */
	static const FName& GetDeleteEmptyFoldersPropertyName() { return DeleteEmptyFoldersPropertyName; }

	/** @return Style property name for the "Advanced Deletion" content browser menu icon. */
	static const FName& GetAdvancedDeletionPropertyName()   { return AdvancedDeletionPropertyName; }

	/** @return Style property name for the "Lock Actors" level editor menu icon. */
	static const FName& GetLockActorsPropertyName()         { return LockActorsPropertyName; }

	/** @return Style property name for the "Unlock Actors" level editor menu icon. */
	static const FName& GetUnlockActorsPropertyName()       { return UnlockActorsPropertyName; }

	/**
	 * @return Style property name for the Scene Outliner selection lock toggle button.
	 *         This name identifies both an FSlateImageBrush (for the header) and an
	 *         FCheckBoxStyle (for the per-row toggle button).
	 */
	static const FName& GetSelectionLockPropertyName()      { return SelectionLockPropertyName; }

private:
	static FName StyleSetName;
	static FName DeleteUnusedAssetsPropertyName;
	static FName DeleteEmptyFoldersPropertyName;
	static FName AdvancedDeletionPropertyName;
	static FName LockActorsPropertyName;
	static FName UnlockActorsPropertyName;
	static FName SelectionLockPropertyName;

	/**
	 * Constructs the FSlateStyleSet, loads all PNG brushes from the plugin's Resources/ folder,
	 * and registers widget styles (e.g., FCheckBoxStyle for the outliner toggle button).
	 *
	 * @return A newly created, fully populated style set.
	 */
	static TSharedRef<FSlateStyleSet> CreateSlateStyleSet();

	/** The single shared instance of the style set. Null until InitializeIcons() is called. */
	static TSharedPtr<FSlateStyleSet> SlateStyleSet;
};
