# ue5-editor-extension

An Unreal Engine 5.0 editor plugin built in C++ that extends the Content Browser, Level Editor, and Scene Outliner with custom asset management and actor selection tools.

Based on the Udemy course [Unreal Engine 5 C++: One Course Solution for Extending Editor](https://www.udemy.com/course/unrealengine5-c-one-course-solution-for-extending-editor/), with architectural improvements, bug fixes, and full Doxygen documentation applied.

📺 [Demo Video](https://www.youtube.com/watch?v=t6G_tmPdAGA) &nbsp;|&nbsp; 📝 [Blog Post](https://nbertoa.wordpress.com/2023/08/29/unreal-5-0-c-custom-editor-tools-through-plugin-development/)

---

## Features

### Content Browser Extensions
Right-clicking any folder in the Content Browser exposes three custom menu entries injected after the built-in "Delete" section via `FContentBrowserModule::GetAllPathViewContextMenuExtenders()`:

- **Delete Unused Assets** — scans the selected folder for assets with zero package referencers and presents a confirmation dialog before deletion. Runs `FixUpRedirectors()` first to ensure stale redirectors don't inflate reference counts.
- **Delete Empty Folders** — recursively finds subdirectories with no assets and deletes them after user confirmation.
- **Advanced Deletion** — opens a custom Slate dock tab (see below).

### Advanced Deletion Tab (Slate)
A nomad dock tab built with `SCompoundWidget` that provides an interactive asset browser for the selected folder:

- Scrollable list view with per-row checkbox, asset class name, asset name, and individual delete button.
- **Filter combo box** with three modes: List All, List Unused Assets, List Assets With The Same Name.
- **Bottom bar** with Delete All (checked assets), Select All, and Deselect All buttons.
- Left-clicking any row syncs the Content Browser to that asset's location via `UEditorAssetLibrary::SyncBrowserToObjects`.
- The tab blocks the single-operation deletion menus while open (and vice versa) to avoid concurrent modification.

### Quick Asset Action (AssetActionUtility)
A `UAssetActionUtility` subclass that adds right-click operations for selected assets in the Content Browser:

- **DuplicateAssets** — creates N numbered copies of each selected asset (`AssetName_1`, `AssetName_2`, …) and saves them immediately.
- **AddPrefixes** — renames assets according to a built-in class-to-prefix map (e.g. `SM_`, `T_`, `MI_`). Handles the `UMaterialInstanceConstant` case by stripping `M_` and `_Inst` before applying `MI_`.
- **RemoveUnusedAssets** — deletes selected assets that have no package referencers.

### Quick Actor Actions Widget (EditorUtilityWidget)
A `UEditorUtilityWidget` exposed to Blueprint with three batch operations for selected level actors:

- **SelectAllActorsWithSimilarName** — strips the last 4 characters from the selected actor's label (removing Unreal's auto-appended `_001`-style suffix) and selects all actors in the level whose label contains the resulting base string.
- **DuplicateActors** — duplicates selected actors N times along a configurable world axis (X/Y/Z) with a configurable offset distance.
- **RandomizeActorTransform** — applies independent random yaw/pitch/roll deltas, uniform scale, and XY location offsets to selected actors. Each axis and transform type has its own enable flag with `EditCondition` metadata to hide range fields when disabled.

### Level Editor Selection Lock
Right-clicking selected actors in the viewport exposes Lock/Unlock entries injected via `FLevelEditorModule::GetAllLevelViewportContextMenuExtenders()`. The lock mechanism works by adding/removing a `"Locked"` actor tag and subscribing to `USelection::SelectObjectEvent` to immediately revert any selection attempt on a locked actor.

Keyboard shortcuts are registered via a `TCommands<>` subclass:
- **Alt + W** — Lock selected actor(s)
- **Alt + Shift + W** — Unlock all locked actors

### Scene Outliner Column
A custom `ISceneOutlinerColumn` (`FOutlinerSelectionLockColumn`) registered as a default column type. It renders a 24 px wide toggle button per actor row using a `FCheckBoxStyle` with distinct brushes for locked/unlocked/hovered states, all defined in the custom `FSlateStyleSet`.

---

## Architecture

```
FSuperManagerModule  (IModuleInterface)
│
├── Content Browser Extension
│     FContentBrowserModule → GetAllPathViewContextMenuExtenders()
│     └── FExtender injected after "Delete" hook point
│
├── Advanced Deletion Tab
│     FGlobalTabmanager → RegisterNomadTabSpawner("AdvancedDeletion")
│     └── SAdvancedDeletionTab  (SCompoundWidget)
│           ├── Filter: FillUnusedAssets / FillSameNameAssets (routed to module)
│           └── Deletion: DeleteAsset / DeleteAssets (routed to module → ObjectTools)
│
├── Level Editor Extension
│     FLevelEditorModule → GetAllLevelViewportContextMenuExtenders()
│     └── FExtender injected before "ActorOptions" hook point
│
├── Custom UI Commands
│     FSuperManagerUICommands  (TCommands<>)
│     └── FUICommandList mapped in FSuperManagerModule::InitCustomUICommands()
│
├── Scene Outliner Column
│     FSceneOutlinerModule → RegisterDefaultColumnType<FOutlinerSelectionLockColumn>()
│     └── FOutlinerSelectionLockColumn  (ISceneOutlinerColumn)
│
├── FSuperManagerStyle  (static)
│     FSlateStyleRegistry → registers custom icon brushes + FCheckBoxStyle
│
├── UQuickAssetAction  (UAssetActionUtility)
│     Content Browser right-click → CallInEditor UFUNCTIONs
│
└── UQuickActorActionsWidget  (UEditorUtilityWidget)
      Blueprint-callable batch actor operations
```

**Actor lock state** is stored as an actor tag (`"Locked"`) rather than a separate data structure. This means the lock persists across editor restarts as long as the level is saved, and it requires no custom serialization — the tag rides along with the actor's existing `Tags` array.

---

## Key Design Decisions

**Plugin-as-coordinator pattern**: `FSuperManagerModule` acts as the single source of truth for asset deletion and actor locking. Both `SAdvancedDeletionTab` and `FOutlinerSelectionLockColumn` call back into the module rather than implementing their own `ObjectTools` or `UEditorActorSubsystem` calls. This keeps the Slate layer free of editor subsystem dependencies and makes the logic testable in isolation.

**Tag-based lock state**: Storing lock state as an actor tag (`AActor::Tags`) is deliberately simple. The alternative — a `TSet<TWeakObjectPtr<AActor>>` in the module — would need to be serialized separately and cleared on level unload. Tags are free, persistent, and already supported by `ActorHasTag()` / `Tags.Add()` / `Tags.Remove()`.

**Nomad tab + `TSharedPtr<SDockTab>` guard**: The `DockTab` member is non-null only while the Advanced Deletion tab is open. Both the "Delete Unused" and "Delete Empty Folders" menus check `DockTab.IsValid()` as a mutex to prevent concurrent modifications to the same folder's asset list.

**`FSlateStyleSet` for custom icons**: Rather than hardcoding icon paths at each call site, all brushes are registered once in `FSuperManagerStyle::CreateSlateStyleSet()` under named `FName` keys. Any system that needs an icon retrieves it by name — decoupling the icon path from its consumers and making texture swaps a one-line change.

---

## Bug Fixes vs. Original Course Code

| Location | Bug | Fix |
|---|---|---|
| `QuickActorActionsWidget.cpp` | `RandomizeActorTransform()` had inverted guard logic — the early return fired when randomization *was* enabled | Corrected condition to `bNoRandomizationEnabled` |
| `QuickAssetAction.cpp` | `if (Prefix == false)` — bool-coercion of pointer | Changed to `if (!Prefix)` |
| `SuperManagerUICommands.cpp` | `#define LOCTEXT_NAMESPACE` duplicated at end of file instead of `#undef` | Changed to `#undef LOCTEXT_NAMESPACE` |
| `OutlinerSelectionLockColumn` | Callback named `OnRowWdigetCheckStateChanged` (typo) | Corrected to `OnRowWidgetCheckStateChanged` |
| All files | `LogTemp` used throughout | Replaced with custom `LogSuperManager` category |

---

## Engine Version

Unreal Engine **5.0**

---

## Repository Structure

```
EditorExtension.uproject
Config/
Plugins/
  SuperManager/
    SuperManager.uplugin
    Source/
      SuperManager/
        SuperManager.Build.cs
        Public/
          SuperManager.h
          ActorActions/QuickActorActionsWidget.h
          AssetActions/QuickAssetAction.h
          CustomOutlinerColumn/OutlinerSelectionLockColumn.h
          CustomStyle/SuperManagerStyle.h
          CustomUICommands/SuperManagerUICommands.h
          SlateWidgets/AdvancedDeletionWidget.h
          Utils/SuperManagerUtils.h
        Private/
          SuperManager.cpp
          ActorActions/QuickActorActionsWidget.cpp
          AssetActions/QuickAssetAction.cpp
          CustomOutlinerColumn/OutlinerSelectionLockColumn.cpp
          CustomStyle/SuperManagerStyle.cpp
          CustomUICommands/SuperManagerUICommands.cpp
          SlateWidgets/AdvancedDeletionWidget.cpp
          Utils/SuperManagerUtils.cpp
```
