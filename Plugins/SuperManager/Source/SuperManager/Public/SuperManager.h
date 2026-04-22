#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

/**
 * @class FSuperManagerModule
 *
 * The primary IModuleInterface for the SuperManager editor plugin.
 *
 * This module acts as the central coordinator for all editor extension subsystems:
 *
 *   ┌─────────────────────────────────────────────────────────────────┐
 *   │                     FSuperManagerModule                         │
 *   │                                                                 │
 *   │  Content Browser Extension  ──►  Asset deletion menus          │
 *   │  Advanced Deletion Tab      ──►  Slate dock tab + widget        │
 *   │  Level Editor Extension     ──►  Actor lock/unlock menus        │
 *   │  Custom UI Commands         ──►  Keyboard shortcut bindings     │
 *   │  Scene Outliner Extension   ──►  Selection lock column          │
 *   └─────────────────────────────────────────────────────────────────┘
 *
 * Public methods (callable from other plugin classes, particularly Slate widgets):
 *   - DeleteAsset / DeleteAssets: centralise ObjectTools::DeleteAssets calls
 *   - FillUnusedAssets / FillSameNameAssets: asset filtering for the deletion widget
 *   - SyncContentBrowser: highlights an asset in the Content Browser
 *   - IsActorSelectionLocked / ProcessLockingForOutliner: lock state accessors for the outliner column
 */
class FSuperManagerModule : public IModuleInterface
{
public:
	// ~ IModuleInterface
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	// ~ End IModuleInterface

	// ── Public asset operations (used by SAdvancedDeletionTab) ────────────

	/**
	 * Deletes a single asset via ObjectTools::DeleteAssets.
	 *
	 * @param AssetData  The asset to delete.
	 * @return           True if at least one asset was deleted.
	 */
	bool DeleteAsset(const FAssetData& AssetData);

	/**
	 * Deletes a batch of assets via ObjectTools::DeleteAssets.
	 *
	 * @param AssetsData  The assets to delete.
	 * @return            True if at least one asset was deleted.
	 */
	bool DeleteAssets(const TArray<FAssetData>& AssetsData);

	/**
	 * Filters AssetsData down to those with zero package referencers and writes
	 * the result into UnusedAssetsData.
	 *
	 * @param AssetsData        Input: the full asset list.
	 * @param UnusedAssetsData  Output: assets with no referencers.
	 */
	void FillUnusedAssets(const TArray<TSharedPtr<FAssetData>>& AssetsData,
	                      TArray<TSharedPtr<FAssetData>>& UnusedAssetsData);

	/**
	 * Filters AssetsData down to those that share a name with at least one other asset,
	 * and writes the result into SameNameAssetsData.
	 *
	 * @param AssetsData          Input: the full asset list.
	 * @param SameNameAssetsData  Output: assets whose name appears more than once.
	 */
	void FillSameNameAssets(const TArray<TSharedPtr<FAssetData>>& AssetsData,
	                        TArray<TSharedPtr<FAssetData>>& SameNameAssetsData);

	/**
	 * Selects and scrolls the Content Browser to the asset at the given path.
	 *
	 * @param AssetPath  The object path of the asset to highlight.
	 */
	void SyncContentBrowser(const FString& AssetPath);

	// ── Public actor lock operations (used by FOutlinerSelectionLockColumn) ──

	/**
	 * Returns whether the given actor carries the "Locked" tag.
	 *
	 * @param Actor  The actor to query. Must be valid.
	 * @return       True if the actor's selection is locked.
	 */
	bool IsActorSelectionLocked(AActor* Actor) const;

	/**
	 * Applies or removes the selection lock for a single actor, called from the Scene Outliner column.
	 * Also deselects the actor if locking, and shows a toast notification.
	 *
	 * @param Actor        The actor to lock or unlock. Must be valid.
	 * @param bShouldLock  True to lock; false to unlock.
	 */
	void ProcessLockingForOutliner(AActor* Actor, bool bShouldLock);

private:
	// ── EditorActorSubsystem ───────────────────────────────────────────────

	/** Cached raw pointer to UEditorActorSubsystem. Not a UPROPERTY — this module is not a UObject. */
	class UEditorActorSubsystem* EditorActorSubsystem{ nullptr };

	/**
	 * Lazily resolves and caches UEditorActorSubsystem on the first call.
	 * @return True if the subsystem is available.
	 */
	bool IsEditorActorSubsystemInitialized();

	// ── Content Browser Menu Extension ────────────────────────────────────

#pragma region CBMenuExtension

	/** Registers the custom path view context menu extender with FContentBrowserModule. */
	void InitCBMenuExtension();

	/**
	 * The extender factory delegate — called each time the user right-clicks a folder in the CB.
	 * Stores the selected paths and returns an FExtender that injects our custom menu entries.
	 */
	TSharedRef<FExtender> CustomCBMenuExtender(const TArray<FString>& SelectedPaths);

	/** Adds all three custom CB menu entries to the builder (delete unused, delete empty, advanced). */
	void AddCBMenuEntry(FMenuBuilder& MenuBuilder);

	/** The folder paths currently selected in the Content Browser (captured per right-click). */
	TArray<FString> SelectedFolderPaths;

	/**
	 * Fixes all ObjectRedirectors under /Game before any reference-count query.
	 * Stale redirectors can falsely inflate reference counts and prevent unused assets from
	 * being identified correctly.
	 */
	void FixUpRedirectors();

	/**
	 * Returns true if the given path is a protected root folder that must not be touched.
	 *
	 * @param AssetPath  The asset or folder path to check.
	 * @return           True for Developers, Collections, __ExternalActors__, __ExternalObjects__.
	 */
	bool IsRootFolder(const FString& AssetPath) const;

#pragma endregion CBMenuExtension

	// ── Delete Unused Assets ───────────────────────────────────────────────

#pragma region DeleteUnusedAssets

	void AddDeleteUnusedAssetsMenuEntry(FMenuBuilder& MenuBuilder);
	void OnDeleteUnusedAssetButtonClicked();

	/**
	 * Scans AssetsPathNames for assets with zero package referencers.
	 * Runs FixUpRedirectors first for accurate results.
	 *
	 * @param AssetsPathNames  Object paths to evaluate.
	 * @return                 Array of FAssetData for unreferenced assets.
	 */
	TArray<FAssetData> GetUnusedAssetsData(const TArray<FString> AssetsPathNames);

#pragma endregion DeleteUnusedAssets

	// ── Delete Empty Folders ───────────────────────────────────────────────

#pragma region DeleteEmptyFolders

	void AddDeleteEmptyFoldersMenuEntry(FMenuBuilder& MenuBuilder);
	void OnDeleteEmptyFoldersButtonClicked();

	/**
	 * Scans the selected folder recursively for directories that contain no assets.
	 *
	 * @param EmptyFolderPathNames  Output: newline-separated display string of empty folder paths.
	 * @param EmptyFoldersPaths     Output: array of empty folder paths ready for deletion.
	 */
	void FillEmptyFolderPathsInfo(FString& EmptyFolderPathNames, TArray<FString>& EmptyFoldersPaths);

#pragma endregion DeleteEmptyFolders

	// ── Advanced Deletion Tab ──────────────────────────────────────────────

#pragma region AdvancedDeletion

	void AddAdvancedDeletionMenuEntry(FMenuBuilder& MenuBuilder);
	void OnAdvancedDeletionButtonClicked();

	/** Registers the "AdvancedDeletion" nomad tab spawner with FGlobalTabmanager. */
	void RegisterAdvancedDeletionTab();

	/** Unregisters the tab spawner — called during ShutdownModule(). */
	void UnregisterAdvancedDeletionTab();

	/**
	 * The tab spawner callback. Constructs and returns the SDockTab containing SAdvancedDeletionTab.
	 *
	 * @param SpawnTabArgs  Unused in this implementation; required by the FOnSpawnTab signature.
	 * @return              The newly created dock tab.
	 */
	TSharedRef<SDockTab> OnSpawnAdvancedDeletionTab(const FSpawnTabArgs& SpawnTabArgs);

	/** Kept alive while the tab is open so we can detect whether it's already open. */
	TSharedPtr<SDockTab> DockTab;

	/**
	 * Collects FAssetData for all valid assets under the currently selected folder.
	 * Skips root/system folders and non-existent paths.
	 *
	 * @return  Array of shared FAssetData pointers, one per asset.
	 */
	TArray<TSharedPtr<FAssetData>> GetAssetsDataUnderSelectedFolder() const;

	/** The registered tab identifier used by FGlobalTabmanager. */
	FName AdvancedDeletionTabName{ TEXT("AdvancedDeletion") };

	/** Clears DockTab and SelectedFolderPaths when the user closes the tab. */
	void OnAdvancedDeletionTabClosed(TSharedRef<SDockTab> TabToClose);

#pragma endregion AdvancedDeletion

	// ── Level Editor Menu Extension ────────────────────────────────────────

#pragma region LevelEditorMenuExtension

	/** Registers the custom level viewport context menu extender with FLevelEditorModule. */
	void InitLevelEditorExtension();

	/**
	 * The extender factory delegate for the level viewport context menu.
	 * Injects lock/unlock entries before the "ActorOptions" section.
	 */
	TSharedRef<FExtender> CustomLevelEditorMenuExtender(const TSharedRef<FUICommandList> UICommandList,
	                                                    const TArray<AActor*> SelectedActors);

	/** Adds both lock and unlock menu entries to the builder. */
	void AddLevelEditorMenuEntry(FMenuBuilder& MenuBuilder);
	void AddLockActorSelectionButtonMenuEntry(FMenuBuilder& MenuBuilder);
	void AddUnlockActorSelectionButtonMenuEntry(FMenuBuilder& MenuBuilder);

	void OnLockActorSelectionButtonClicked();
	void OnUnlockActorSelectionButtonClicked();

	/** Subscribes to USelection::SelectObjectEvent to intercept selection of locked actors. */
	void InitCustomSelectionEvent();

	/**
	 * Fired by USelection::SelectObjectEvent for every object the user attempts to select.
	 * If the selected object is a locked actor, its selection state is immediately reverted.
	 *
	 * @param SelectedObject  The object that was just selected (may not be an AActor).
	 */
	void OnActorSelected(UObject* SelectedObject);

	/** Adds the "Locked" tag to the actor, making it unselectable. */
	void LockActorSelection(AActor* Actor);

	/** Removes the "Locked" tag from the actor, restoring selectability. */
	void UnlockActorSelection(AActor* Actor);

	/** Forces a full refresh of the Scene Outliner to update lock column icons. */
	void RefreshSceneOutliner();

#pragma endregion LevelEditorMenuExtension

	// ── Custom UI Commands (keyboard shortcuts) ────────────────────────────

#pragma region CustomEditorUICommands

	/** The command list that maps FSuperManagerUICommands to C++ callbacks. */
	TSharedPtr<class FUICommandList> CustomUICommands;

	/** Registers FSuperManagerUICommands and maps them to their handler functions. */
	void InitCustomUICommands();

	/** Hotkey handler for LockActorSelection (Alt+W). */
	void OnSelectionLockHotKeyPressed();

	/** Hotkey handler for UnlockActorSelection (Alt+Shift+W). */
	void OnUnlockActorSelectionHotKeyPressed();

#pragma endregion CustomEditorUICommands

	// ── Scene Outliner Column Extension ───────────────────────────────────

#pragma region SceneOutlinerExtension

	/** Registers FOutlinerSelectionLockColumn as a default column type with FSceneOutlinerModule. */
	void InitSceneOutlinerColumnExtension();

	/**
	 * Factory callback invoked by the outliner to create the column instance.
	 *
	 * @param SceneOutliner  The outliner instance that owns this column.
	 * @return               A new FOutlinerSelectionLockColumn instance.
	 */
	TSharedRef<class ISceneOutlinerColumn> OnCreateSelectionLockColumn(class ISceneOutliner& SceneOutliner);

	/** Unregisters the column type — called during ShutdownModule(). */
	void UnregisterSceneOutlinerColumnExtension();

#pragma endregion SceneOutlinerExtension
};
