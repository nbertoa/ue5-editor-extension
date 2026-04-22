#include "SuperManager.h"

#include "AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "ContentBrowserModule.h"
#include "CustomOutlinerColumn/OutlinerSelectionLockColumn.h"
#include "CustomStyle/SuperManagerStyle.h"
#include "CustomUICommands/SuperManagerUICommands.h"
#include "EditorAssetLibrary.h"
#include "Engine/Selection.h"
#include "LevelEditor.h"
#include "ObjectTools.h"
#include "SceneOutlinerModule.h"
#include "SlateWidgets/AdvancedDeletionWidget.h"
#include "Subsystems/EditorActorSubsystem.h"
#include "Utils/SuperManagerUtils.h"

#define LOCTEXT_NAMESPACE "FSuperManagerModule"

// The tag used to identify locked actors. Stored as a macro so it stays consistent
// between LockActorSelection, UnlockActorSelection, and IsActorSelectionLocked.
#define LOCKED_ACTOR_TAG "Locked"

// ─── Module Lifecycle ─────────────────────────────────────────────────────────

void FSuperManagerModule::StartupModule()
{
	// Initialise the custom Slate style set first — other systems may reference icons during startup.
	FSuperManagerStyle::InitializeIcons();

	InitCBMenuExtension();

	RegisterAdvancedDeletionTab();

	// Commands must be registered before InitCustomUICommands() tries to map actions to them.
	FSuperManagerUICommands::Register();
	InitCustomUICommands();

	InitLevelEditorExtension();

	// Subscribe to USelection::SelectObjectEvent so we can intercept locked actor selections.
	InitCustomSelectionEvent();

	InitSceneOutlinerColumnExtension();

	UE_LOG(LogSuperManager, Log, TEXT("FSuperManagerModule: StartupModule complete."));
}

void FSuperManagerModule::ShutdownModule()
{
	// Unregister all editor extensions in reverse startup order.
	UnregisterAdvancedDeletionTab();
	FSuperManagerStyle::ShutDown();
	FSuperManagerUICommands::Unregister();
	UnregisterSceneOutlinerColumnExtension();

	UE_LOG(LogSuperManager, Log, TEXT("FSuperManagerModule: ShutdownModule complete."));
}

// ─── Public Asset Operations ──────────────────────────────────────────────────

bool FSuperManagerModule::DeleteAsset(const FAssetData& AssetData)
{
	TArray<FAssetData> AssetDataArray;
	AssetDataArray.Add(AssetData);
	return ObjectTools::DeleteAssets(AssetDataArray) > 0;
}

bool FSuperManagerModule::DeleteAssets(const TArray<FAssetData>& AssetsData)
{
	return ObjectTools::DeleteAssets(AssetsData) > 0;
}

void FSuperManagerModule::FillUnusedAssets(const TArray<TSharedPtr<FAssetData>>& AssetsData,
                                           TArray<TSharedPtr<FAssetData>>& UnusedAssetsData)
{
	UnusedAssetsData.Empty();

	for (const TSharedPtr<FAssetData>& AssetData : AssetsData)
	{
		if (!AssetData.IsValid())
		{
			continue;
		}

		const TArray<FString> Referencers =
			UEditorAssetLibrary::FindPackageReferencersForAsset(AssetData->ObjectPath.ToString());

		if (Referencers.IsEmpty())
		{
			UnusedAssetsData.Add(AssetData);
		}
	}
}

void FSuperManagerModule::FillSameNameAssets(const TArray<TSharedPtr<FAssetData>>& AssetsData,
                                             TArray<TSharedPtr<FAssetData>>& SameNameAssetsData)
{
	SameNameAssetsData.Empty();

	// Build a multimap keyed by asset name to efficiently find duplicates.
	TMultiMap<FString, TSharedPtr<FAssetData>> AssetDataByName;
	for (const TSharedPtr<FAssetData>& AssetData : AssetsData)
	{
		if (AssetData.IsValid())
		{
			AssetDataByName.Emplace(AssetData->AssetName.ToString(), AssetData);
		}
	}

	// For each asset, check if its name has more than one entry in the multimap.
	for (const TSharedPtr<FAssetData>& AssetData : AssetsData)
	{
		if (!AssetData.IsValid())
		{
			continue;
		}

		TArray<TSharedPtr<FAssetData>> SharedNameAssets;
		AssetDataByName.MultiFind(AssetData->AssetName.ToString(), SharedNameAssets);

		// Only include in the output if there is at least one other asset with the same name.
		if (SharedNameAssets.Num() > 1)
		{
			for (const TSharedPtr<FAssetData>& SharedAsset : SharedNameAssets)
			{
				check(SharedAsset.IsValid());
				SameNameAssetsData.AddUnique(SharedAsset);
			}
		}
	}
}

void FSuperManagerModule::SyncContentBrowser(const FString& AssetPath)
{
	TArray<FString> PathsToSync;
	PathsToSync.Add(AssetPath);
	UEditorAssetLibrary::SyncBrowserToObjects(PathsToSync);
}

// ─── EditorActorSubsystem ─────────────────────────────────────────────────────

bool FSuperManagerModule::IsEditorActorSubsystemInitialized()
{
	if (EditorActorSubsystem == nullptr)
	{
		EditorActorSubsystem = GEditor->GetEditorSubsystem<UEditorActorSubsystem>();
	}

	if (EditorActorSubsystem == nullptr)
	{
		UE_LOG(LogSuperManager, Error,
		       TEXT("FSuperManagerModule: UEditorActorSubsystem could not be resolved."));
	}

	return EditorActorSubsystem != nullptr;
}

// ─── Content Browser Menu Extension ──────────────────────────────────────────

#pragma region CBMenuExtension

void FSuperManagerModule::InitCBMenuExtension()
{
	FContentBrowserModule& CBModule =
		FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"));

	// Inject our extender factory into the path view context menu extenders array.
	TArray<FContentBrowserMenuExtender_SelectedPaths>& MenuExtenders =
		CBModule.GetAllPathViewContextMenuExtenders();

	FContentBrowserMenuExtender_SelectedPaths Delegate;
	Delegate.BindRaw(this, &FSuperManagerModule::CustomCBMenuExtender);
	MenuExtenders.Add(Delegate);
}

TSharedRef<FExtender> FSuperManagerModule::CustomCBMenuExtender(const TArray<FString>& SelectedPaths)
{
	TSharedRef<FExtender> MenuExtender(new FExtender());

	if (!SelectedPaths.IsEmpty())
	{
		// Store the selected paths so the button callbacks can reference them later.
		SelectedFolderPaths = SelectedPaths;

		FMenuExtensionDelegate EntryDelegate =
			FMenuExtensionDelegate::CreateRaw(this, &FSuperManagerModule::AddCBMenuEntry);

		// Insert our entries immediately after the built-in "Delete" section.
		MenuExtender->AddMenuExtension(FName(TEXT("Delete")),
		                               EExtensionHook::After,
		                               TSharedPtr<FUICommandList>(),
		                               EntryDelegate);
	}

	return MenuExtender;
}

void FSuperManagerModule::AddCBMenuEntry(FMenuBuilder& MenuBuilder)
{
	AddDeleteUnusedAssetsMenuEntry(MenuBuilder);
	AddDeleteEmptyFoldersMenuEntry(MenuBuilder);
	AddAdvancedDeletionMenuEntry(MenuBuilder);
}

void FSuperManagerModule::FixUpRedirectors()
{
	FAssetRegistryModule& AssetRegistryModule =
		FModuleManager::Get().LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	FARFilter Filter;
	Filter.bRecursivePaths = true;
	Filter.PackagePaths.Emplace(TEXT("/Game"));
	Filter.ClassNames.Emplace(TEXT("ObjectRedirector"));

	TArray<FAssetData> AllRedirectors;
	AssetRegistry.GetAssets(Filter, AllRedirectors);

	TArray<UObjectRedirector*> RedirectorsToFix;
	for (const FAssetData& AssetData : AllRedirectors)
	{
		UObjectRedirector* Redirector = Cast<UObjectRedirector>(AssetData.GetAsset());
		if (Redirector)
		{
			RedirectorsToFix.Add(Redirector);
		}
	}

	if (RedirectorsToFix.IsEmpty())
	{
		return;
	}

	FAssetToolsModule& AssetToolsModule =
		FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools"));
	AssetToolsModule.Get().FixupReferencers(RedirectorsToFix);
}

bool FSuperManagerModule::IsRootFolder(const FString& AssetPath) const
{
	// These system folders must never be touched by bulk operations.
	return AssetPath.Contains(TEXT("Developers"))          ||
	       AssetPath.Contains(TEXT("Collections"))         ||
	       AssetPath.Contains(TEXT("__ExternalActors__"))  ||
	       AssetPath.Contains(TEXT("__ExternalObjects__"));
}

#pragma endregion CBMenuExtension

// ─── Delete Unused Assets ─────────────────────────────────────────────────────

#pragma region DeleteUnusedAssets

void FSuperManagerModule::AddDeleteUnusedAssetsMenuEntry(FMenuBuilder& MenuBuilder)
{
	const FSlateIcon Icon(FSuperManagerStyle::GetStyleSetName(),
	                      FSuperManagerStyle::GetDeleteUnusedAssetsPropertyName());

	MenuBuilder.AddMenuEntry(
		FText::FromString(TEXT("Delete Unused Assets")),
		FText::FromString(TEXT("Safely delete all unused assets under the selected folder")),
		Icon,
		FExecuteAction::CreateRaw(this, &FSuperManagerModule::OnDeleteUnusedAssetButtonClicked));
}

void FSuperManagerModule::OnDeleteUnusedAssetButtonClicked()
{
	// Block this operation while the Advanced Deletion tab is open — both modify the same folder.
	if (DockTab.IsValid())
	{
		SuperManagerUtils::ShowOkMsgDialog(TEXT("Please close the Advanced Deletion tab before running this operation."));
		return;
	}

	if (SelectedFolderPaths.Num() > 1)
	{
		SuperManagerUtils::ShowOkMsgDialog(TEXT("Please select a single folder."));
		return;
	}

	check(!SelectedFolderPaths.IsEmpty());
	const TArray<FString> AssetsPathNames = UEditorAssetLibrary::ListAssets(SelectedFolderPaths[0]);

	if (AssetsPathNames.IsEmpty())
	{
		SuperManagerUtils::ShowOkMsgDialog(TEXT("No assets found under the selected folder."));
		return;
	}

	const TArray<FAssetData> UnusedAssetsData = GetUnusedAssetsData(AssetsPathNames);

	if (UnusedAssetsData.IsEmpty())
	{
		SuperManagerUtils::ShowOkMsgDialog(TEXT("No unused assets found."));
		return;
	}

	// Confirm with the user before deleting.
	FString Msg = TEXT("Found ") + FString::FromInt(UnusedAssetsData.Num()) + TEXT(" unused assets.\nWould you like to proceed?");
	if (SuperManagerUtils::ShowYesNoMsgDialog(Msg))
	{
		ObjectTools::DeleteAssets(UnusedAssetsData);
	}
}

TArray<FAssetData> FSuperManagerModule::GetUnusedAssetsData(const TArray<FString> AssetsPathNames)
{
	// Run redirector cleanup before querying referencers for accurate results.
	FixUpRedirectors();

	TArray<FAssetData> UnusedAssetsData;

	for (const FString& AssetPathName : AssetsPathNames)
	{
		if (IsRootFolder(AssetPathName))
		{
			continue;
		}

		if (!UEditorAssetLibrary::DoesAssetExist(AssetPathName))
		{
			continue;
		}

		const TArray<FString> Referencers =
			UEditorAssetLibrary::FindPackageReferencersForAsset(AssetPathName);

		if (Referencers.IsEmpty())
		{
			UnusedAssetsData.Add(UEditorAssetLibrary::FindAssetData(AssetPathName));
		}
	}

	return UnusedAssetsData;
}

#pragma endregion DeleteUnusedAssets

// ─── Delete Empty Folders ─────────────────────────────────────────────────────

#pragma region DeleteEmptyFolders

void FSuperManagerModule::AddDeleteEmptyFoldersMenuEntry(FMenuBuilder& MenuBuilder)
{
	const FSlateIcon Icon(FSuperManagerStyle::GetStyleSetName(),
	                      FSuperManagerStyle::GetDeleteEmptyFoldersPropertyName());

	MenuBuilder.AddMenuEntry(
		FText::FromString(TEXT("Delete Empty Folders")),
		FText::FromString(TEXT("Safely delete all empty folders under the selected folder")),
		Icon,
		FExecuteAction::CreateRaw(this, &FSuperManagerModule::OnDeleteEmptyFoldersButtonClicked));
}

void FSuperManagerModule::OnDeleteEmptyFoldersButtonClicked()
{
	if (DockTab.IsValid())
	{
		SuperManagerUtils::ShowOkMsgDialog(TEXT("Please close the Advanced Deletion tab before running this operation."));
		return;
	}

	FixUpRedirectors();

	FString EmptyFolderPathNames;
	TArray<FString> EmptyFoldersPaths;
	FillEmptyFolderPathsInfo(EmptyFolderPathNames, EmptyFoldersPaths);

	if (EmptyFoldersPaths.IsEmpty())
	{
		SuperManagerUtils::ShowOkMsgDialog(TEXT("No empty folders found under the selected folder."));
		return;
	}

	const FString Msg = TEXT("Empty folders found:\n") + EmptyFolderPathNames + TEXT("\nWould you like to delete them all?");
	if (!SuperManagerUtils::ShowYesNoMsgDialog(Msg))
	{
		return;
	}

	uint32 DeletedCount = 0;
	for (const FString& EmptyFolderPath : EmptyFoldersPaths)
	{
		if (UEditorAssetLibrary::DeleteDirectory(EmptyFolderPath))
		{
			++DeletedCount;
		}
		else
		{
			UE_LOG(LogSuperManager, Warning,
			       TEXT("FSuperManagerModule::OnDeleteEmptyFoldersButtonClicked — failed to delete: %s"),
			       *EmptyFolderPath);
			SuperManagerUtils::Print(TEXT("Failed to delete: ") + EmptyFolderPath, FColor::Red);
		}
	}

	if (DeletedCount > 0)
	{
		SuperManagerUtils::ShowNotifyInfo(
			TEXT("Successfully deleted ") + FString::FromInt(DeletedCount) + TEXT(" empty folders."));
	}
}

void FSuperManagerModule::FillEmptyFolderPathsInfo(FString& EmptyFolderPathNames,
                                                   TArray<FString>& EmptyFoldersPaths)
{
	check(!SelectedFolderPaths.IsEmpty());

	// List all assets AND directories recursively so we can find empty subdirectories.
	const TArray<FString> AllPaths =
		UEditorAssetLibrary::ListAssets(SelectedFolderPaths[0], /*bRecursive=*/true, /*bIncludeFolder=*/true);

	for (const FString& FolderPath : AllPaths)
	{
		if (IsRootFolder(FolderPath))
		{
			continue;
		}

		if (!UEditorAssetLibrary::DoesDirectoryExist(FolderPath))
		{
			continue;
		}

		if (!UEditorAssetLibrary::DoesDirectoryHaveAssets(FolderPath))
		{
			EmptyFolderPathNames.Append(FolderPath);
			EmptyFolderPathNames.Append(TEXT("\n"));
			EmptyFoldersPaths.Add(FolderPath);
		}
	}
}

#pragma endregion DeleteEmptyFolders

// ─── Advanced Deletion Tab ────────────────────────────────────────────────────

#pragma region AdvancedDeletion

void FSuperManagerModule::AddAdvancedDeletionMenuEntry(FMenuBuilder& MenuBuilder)
{
	const FSlateIcon Icon(FSuperManagerStyle::GetStyleSetName(),
	                      FSuperManagerStyle::GetAdvancedDeletionPropertyName());

	MenuBuilder.AddMenuEntry(
		FText::FromString(TEXT("Advanced Deletion")),
		FText::FromString(TEXT("Open the Advanced Deletion tab to list and delete assets by condition")),
		Icon,
		FExecuteAction::CreateRaw(this, &FSuperManagerModule::OnAdvancedDeletionButtonClicked));
}

void FSuperManagerModule::OnAdvancedDeletionButtonClicked()
{
	// Fix redirectors before loading asset data to ensure reference counts are accurate.
	FixUpRedirectors();
	FGlobalTabmanager::Get()->TryInvokeTab(AdvancedDeletionTabName);
}

void FSuperManagerModule::RegisterAdvancedDeletionTab()
{
	FTabSpawnerEntry& TabSpawnerEntry =
		FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
			AdvancedDeletionTabName,
			FOnSpawnTab::CreateRaw(this, &FSuperManagerModule::OnSpawnAdvancedDeletionTab));

	TabSpawnerEntry.SetDisplayName(FText::FromString(TEXT("Advanced Deletion")));

	const FSlateIcon Icon(FSuperManagerStyle::GetStyleSetName(),
	                      FSuperManagerStyle::GetAdvancedDeletionPropertyName());
	TabSpawnerEntry.SetIcon(Icon);
}

void FSuperManagerModule::UnregisterAdvancedDeletionTab()
{
	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(AdvancedDeletionTabName);
}

TSharedRef<SDockTab> FSuperManagerModule::OnSpawnAdvancedDeletionTab(const FSpawnTabArgs& SpawnTabArgs)
{
	// If no folder is selected (e.g., tab invoked programmatically without a CB selection),
	// return an empty tab rather than crashing on an empty SelectedFolderPaths.
	if (SelectedFolderPaths.IsEmpty())
	{
		UE_LOG(LogSuperManager, Warning,
		       TEXT("FSuperManagerModule::OnSpawnAdvancedDeletionTab — no folder selected; spawning empty tab."));
		return SNew(SDockTab).TabRole(ETabRole::NomadTab);
	}

	DockTab = SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SAdvancedDeletionTab)
				.AssetsData(GetAssetsDataUnderSelectedFolder())
				.CurrentSelectedFolder(SelectedFolderPaths[0])
		];

	DockTab->SetOnTabClosed(
		SDockTab::FOnTabClosedCallback::CreateRaw(this, &FSuperManagerModule::OnAdvancedDeletionTabClosed));

	return DockTab.ToSharedRef();
}

TArray<TSharedPtr<FAssetData>> FSuperManagerModule::GetAssetsDataUnderSelectedFolder() const
{
	TArray<TSharedPtr<FAssetData>> AssetsData;

	check(!SelectedFolderPaths.IsEmpty());
	const TArray<FString> AssetsPathNames = UEditorAssetLibrary::ListAssets(SelectedFolderPaths[0]);

	for (const FString& AssetPathName : AssetsPathNames)
	{
		if (IsRootFolder(AssetPathName))
		{
			continue;
		}

		if (!UEditorAssetLibrary::DoesAssetExist(AssetPathName))
		{
			continue;
		}

		const FAssetData AssetData = UEditorAssetLibrary::FindAssetData(AssetPathName);
		AssetsData.Add(MakeShared<FAssetData>(AssetData));
	}

	return AssetsData;
}

void FSuperManagerModule::OnAdvancedDeletionTabClosed(TSharedRef<SDockTab> TabToClose)
{
	if (DockTab.IsValid())
	{
		// Reset so DockTab.IsValid() returns false — used as the "is tab open?" guard elsewhere.
		DockTab.Reset();
		SelectedFolderPaths.Empty();
	}
}

#pragma endregion AdvancedDeletion

// ─── Level Editor Menu Extension ─────────────────────────────────────────────

#pragma region LevelEditorMenuExtension

void FSuperManagerModule::InitLevelEditorExtension()
{
	FLevelEditorModule& LevelEditorModule =
		FModuleManager::LoadModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));

	TArray<FLevelEditorModule::FLevelViewportMenuExtender_SelectedActors>& MenuExtenders =
		LevelEditorModule.GetAllLevelViewportContextMenuExtenders();

	FLevelEditorModule::FLevelViewportMenuExtender_SelectedActors Delegate;
	Delegate.BindRaw(this, &FSuperManagerModule::CustomLevelEditorMenuExtender);
	MenuExtenders.Add(Delegate);

	// Append our custom command list to the level editor's global actions so the hotkeys work
	// even when the context menu is not open.
	LevelEditorModule.GetGlobalLevelEditorActions()->Append(CustomUICommands.ToSharedRef());
}

TSharedRef<FExtender>
FSuperManagerModule::CustomLevelEditorMenuExtender(const TSharedRef<FUICommandList> UICommandList,
                                                   const TArray<AActor*> SelectedActors)
{
	TSharedRef<FExtender> MenuExtender = MakeShareable(new FExtender());

	if (!SelectedActors.IsEmpty())
	{
		MenuExtender->AddMenuExtension(
			FName(TEXT("ActorOptions")),
			EExtensionHook::Before,
			UICommandList,
			FMenuExtensionDelegate::CreateRaw(this, &FSuperManagerModule::AddLevelEditorMenuEntry));
	}

	return MenuExtender;
}

void FSuperManagerModule::AddLevelEditorMenuEntry(FMenuBuilder& MenuBuilder)
{
	AddLockActorSelectionButtonMenuEntry(MenuBuilder);
	AddUnlockActorSelectionButtonMenuEntry(MenuBuilder);
}

void FSuperManagerModule::AddLockActorSelectionButtonMenuEntry(FMenuBuilder& MenuBuilder)
{
	const FSlateIcon Icon(FSuperManagerStyle::GetStyleSetName(),
	                      FSuperManagerStyle::GetLockActorsPropertyName());

	MenuBuilder.AddMenuEntry(
		FText::FromString(TEXT("Lock Actor Selection")),
		FText::FromString(TEXT("Prevent the selected actor(s) from being selected in the viewport")),
		Icon,
		FExecuteAction::CreateRaw(this, &FSuperManagerModule::OnLockActorSelectionButtonClicked));
}

void FSuperManagerModule::AddUnlockActorSelectionButtonMenuEntry(FMenuBuilder& MenuBuilder)
{
	const FSlateIcon Icon(FSuperManagerStyle::GetStyleSetName(),
	                      FSuperManagerStyle::GetUnlockActorsPropertyName());

	MenuBuilder.AddMenuEntry(
		FText::FromString(TEXT("Unlock Actor Selection")),
		FText::FromString(TEXT("Remove the selection constraint from all locked actors")),
		Icon,
		FExecuteAction::CreateRaw(this, &FSuperManagerModule::OnUnlockActorSelectionButtonClicked));
}

void FSuperManagerModule::OnLockActorSelectionButtonClicked()
{
	if (!IsEditorActorSubsystemInitialized())
	{
		return;
	}

	TArray<AActor*> SelectedActors = EditorActorSubsystem->GetSelectedLevelActors();
	if (SelectedActors.IsEmpty())
	{
		SuperManagerUtils::ShowNotifyInfo(TEXT("No actor selected."));
		return;
	}

	FString LockedActorNames = TEXT("Locked selection for:");
	for (AActor* Actor : SelectedActors)
	{
		if (!IsValid(Actor))
		{
			continue;
		}

		LockActorSelection(Actor);
		EditorActorSubsystem->SetActorSelectionState(Actor, /*bSelected=*/false);

		LockedActorNames.Append(TEXT("\n"));
		LockedActorNames.Append(Actor->GetActorLabel());
	}

	RefreshSceneOutliner();
	SuperManagerUtils::ShowNotifyInfo(LockedActorNames);
}

void FSuperManagerModule::OnUnlockActorSelectionButtonClicked()
{
	if (!IsEditorActorSubsystemInitialized())
	{
		return;
	}

	// Collect all currently locked actors in the level.
	TArray<AActor*> LockedActors;
	for (AActor* Actor : EditorActorSubsystem->GetAllLevelActors())
	{
		if (IsValid(Actor) && IsActorSelectionLocked(Actor))
		{
			LockedActors.Add(Actor);
		}
	}

	if (LockedActors.IsEmpty())
	{
		SuperManagerUtils::ShowNotifyInfo(TEXT("No locked actors found in the level."));
		return;
	}

	FString UnlockedActorNames = TEXT("Lifted selection constraint for:");
	for (AActor* Actor : LockedActors)
	{
		UnlockActorSelection(Actor);
		UnlockedActorNames.Append(TEXT("\n"));
		UnlockedActorNames.Append(Actor->GetActorLabel());
	}

	RefreshSceneOutliner();
	SuperManagerUtils::ShowNotifyInfo(UnlockedActorNames);
}

void FSuperManagerModule::InitCustomSelectionEvent()
{
	USelection* UserSelection = GEditor->GetSelectedActors();
	UserSelection->SelectObjectEvent.AddRaw(this, &FSuperManagerModule::OnActorSelected);
}

void FSuperManagerModule::OnActorSelected(UObject* SelectedObject)
{
	if (!IsEditorActorSubsystemInitialized())
	{
		return;
	}

	AActor* Actor = Cast<AActor>(SelectedObject);
	if (!IsValid(Actor))
	{
		return;
	}

	// Immediately revert the selection if the actor is locked.
	if (IsActorSelectionLocked(Actor))
	{
		EditorActorSubsystem->SetActorSelectionState(Actor, /*bSelected=*/false);
	}
}

void FSuperManagerModule::LockActorSelection(AActor* Actor)
{
	if (!ensureMsgf(IsValid(Actor), TEXT("FSuperManagerModule::LockActorSelection — Actor is null.")))
	{
		return;
	}

	if (!Actor->ActorHasTag(LOCKED_ACTOR_TAG))
	{
		Actor->Tags.Add(LOCKED_ACTOR_TAG);
	}
}

void FSuperManagerModule::UnlockActorSelection(AActor* Actor)
{
	if (!ensureMsgf(IsValid(Actor), TEXT("FSuperManagerModule::UnlockActorSelection — Actor is null.")))
	{
		return;
	}

	if (Actor->ActorHasTag(LOCKED_ACTOR_TAG))
	{
		Actor->Tags.Remove(LOCKED_ACTOR_TAG);
	}
}

bool FSuperManagerModule::IsActorSelectionLocked(AActor* Actor) const
{
	if (!ensureMsgf(IsValid(Actor), TEXT("FSuperManagerModule::IsActorSelectionLocked — Actor is null.")))
	{
		return false;
	}

	return Actor->ActorHasTag(LOCKED_ACTOR_TAG);
}

void FSuperManagerModule::RefreshSceneOutliner()
{
	FLevelEditorModule& LevelEditorModule =
		FModuleManager::LoadModuleChecked<FLevelEditorModule>(TEXT("LevelEditor"));

	TSharedPtr<ISceneOutliner> SceneOutliner =
		LevelEditorModule.GetFirstLevelEditor()->GetSceneOutliner();

	if (SceneOutliner.IsValid())
	{
		SceneOutliner->FullRefresh();
	}
}

void FSuperManagerModule::ProcessLockingForOutliner(AActor* Actor, const bool bShouldLock)
{
	if (!IsEditorActorSubsystemInitialized())
	{
		return;
	}

	if (!IsValid(Actor))
	{
		UE_LOG(LogSuperManager, Warning,
		       TEXT("FSuperManagerModule::ProcessLockingForOutliner — called with null Actor."));
		return;
	}

	if (bShouldLock)
	{
		LockActorSelection(Actor);
		EditorActorSubsystem->SetActorSelectionState(Actor, /*bSelected=*/false);
		SuperManagerUtils::ShowNotifyInfo(TEXT("Locked selection for:\n") + Actor->GetActorLabel());
	}
	else
	{
		UnlockActorSelection(Actor);
		SuperManagerUtils::ShowNotifyInfo(TEXT("Removed selection lock for:\n") + Actor->GetActorLabel());
	}
}

#pragma endregion LevelEditorMenuExtension

// ─── Custom UI Commands ───────────────────────────────────────────────────────

#pragma region CustomEditorUICommands

void FSuperManagerModule::InitCustomUICommands()
{
	CustomUICommands = MakeShareable(new FUICommandList());

	// Map LockActorSelection command (Alt+W) to the same handler as the menu button.
	CustomUICommands->MapAction(
		FSuperManagerUICommands::Get().LockActorSelection,
		FExecuteAction::CreateRaw(this, &FSuperManagerModule::OnSelectionLockHotKeyPressed));

	// Map UnlockActorSelection command (Alt+Shift+W) similarly.
	CustomUICommands->MapAction(
		FSuperManagerUICommands::Get().UnlockActorSelection,
		FExecuteAction::CreateRaw(this, &FSuperManagerModule::OnUnlockActorSelectionHotKeyPressed));
}

void FSuperManagerModule::OnSelectionLockHotKeyPressed()
{
	// Delegate to the existing button handler — hotkey and menu button share the same logic.
	OnLockActorSelectionButtonClicked();
}

void FSuperManagerModule::OnUnlockActorSelectionHotKeyPressed()
{
	OnUnlockActorSelectionButtonClicked();
}

#pragma endregion CustomEditorUICommands

// ─── Scene Outliner Column Extension ─────────────────────────────────────────

#pragma region SceneOutlinerExtension

void FSuperManagerModule::InitSceneOutlinerColumnExtension()
{
	FSceneOutlinerModule& SceneOutlinerModule =
		FModuleManager::LoadModuleChecked<FSceneOutlinerModule>(TEXT("SceneOutliner"));

	// Priority 1: our lock column appears just after the built-in visibility toggle (priority 0).
	FSceneOutlinerColumnInfo ColumnInfo(
		ESceneOutlinerColumnVisibility::Visible,
		1,
		FCreateSceneOutlinerColumn::CreateRaw(this, &FSuperManagerModule::OnCreateSelectionLockColumn));

	SceneOutlinerModule.RegisterDefaultColumnType<FOutlinerSelectionLockColumn>(ColumnInfo);
}

TSharedRef<ISceneOutlinerColumn>
FSuperManagerModule::OnCreateSelectionLockColumn(ISceneOutliner& SceneOutliner)
{
	return MakeShareable(new FOutlinerSelectionLockColumn(SceneOutliner));
}

void FSuperManagerModule::UnregisterSceneOutlinerColumnExtension()
{
	FSceneOutlinerModule& SceneOutlinerModule =
		FModuleManager::LoadModuleChecked<FSceneOutlinerModule>(TEXT("SceneOutliner"));
	SceneOutlinerModule.UnRegisterColumnType<FOutlinerSelectionLockColumn>();
}

#pragma endregion SceneOutlinerExtension

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FSuperManagerModule, SuperManager)
