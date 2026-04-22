#include "AssetActions/QuickAssetAction.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "EditorAssetLibrary.h"
#include "EditorUtilityLibrary.h"
#include "ObjectTools.h"
#include "Utils/SuperManagerUtils.h"

void UQuickAssetAction::DuplicateAssets(const int32 AssetCount)
{
	if (AssetCount <= 0)
	{
		SuperManagerUtils::ShowMsgDialog(EAppMsgType::Ok, TEXT("Please enter a valid number greater than 0."));
		return;
	}

	const TArray<FAssetData> SelectedAssetsData = UEditorUtilityLibrary::GetSelectedAssetData();
	if (SelectedAssetsData.IsEmpty())
	{
		SuperManagerUtils::ShowNotifyInfo(TEXT("No assets selected."));
		return;
	}

	uint32 NewAssetCount = 0;

	for (const FAssetData& SourceAssetData : SelectedAssetsData)
	{
		const FString SourceAssetPath        = SourceAssetData.ObjectPath.ToString();
		const FString SourceAssetName        = SourceAssetData.AssetName.ToString();
		const FString SourceAssetPackagePath = SourceAssetData.PackagePath.ToString();

		for (int32 i = 0; i < AssetCount; ++i)
		{
			// Build destination path: OriginalName_1, OriginalName_2, etc.
			const FString DestAssetName = SourceAssetName + TEXT("_") + FString::FromInt(i + 1);
			const FString DestAssetPath = FPaths::Combine(SourceAssetPackagePath, DestAssetName);

			UObject* NewAsset = UEditorAssetLibrary::DuplicateAsset(SourceAssetPath, DestAssetPath);
			if (NewAsset)
			{
				UEditorAssetLibrary::SaveAsset(DestAssetPath, /*bOnlyIfIsDirty=*/false);
				++NewAssetCount;
			}
			else
			{
				UE_LOG(LogSuperManager, Error,
				       TEXT("UQuickAssetAction::DuplicateAssets — failed to duplicate: %s"),
				       *SourceAssetPath);
				SuperManagerUtils::ShowNotifyInfo(TEXT("Duplication failed for: ") + SourceAssetPath);
			}
		}
	}

	if (NewAssetCount > 0)
	{
		SuperManagerUtils::ShowNotifyInfo(
			TEXT("Successfully duplicated ") + FString::FromInt(NewAssetCount) + TEXT(" assets."));
	}
}

void UQuickAssetAction::AddPrefixes()
{
	TArray<UObject*> SelectedObjects = UEditorUtilityLibrary::GetSelectedAssets();
	if (SelectedObjects.IsEmpty())
	{
		SuperManagerUtils::ShowNotifyInfo(TEXT("No assets selected."));
		return;
	}

	int32 RenamedCount = 0;

	for (UObject* SelectedObject : SelectedObjects)
	{
		if (!IsValid(SelectedObject))
		{
			UE_LOG(LogSuperManager, Warning,
			       TEXT("UQuickAssetAction::AddPrefixes — skipping null/invalid asset."));
			continue;
		}

		const FString* Prefix = PrefixMap.Find(SelectedObject->GetClass());

		// Class not in the map — log and skip rather than silently doing nothing.
		// Original code used `if (Prefix == false)` which is a bool-coercion on a pointer;
		// the correct idiom is `if (!Prefix)`.
		if (!Prefix || Prefix->IsEmpty())
		{
			UE_LOG(LogSuperManager, Warning,
			       TEXT("UQuickAssetAction::AddPrefixes — no prefix defined for class: %s"),
			       *SelectedObject->GetClass()->GetName());
			SuperManagerUtils::Print(
				TEXT("Failed to find prefix for class ") + SelectedObject->GetClass()->GetName(),
				FColor::Red);
			continue;
		}

		FString ObjectName = SelectedObject->GetName();

		// Skip if the prefix is already present — avoids double-prefixing on repeated calls.
		if (ObjectName.StartsWith(*Prefix))
		{
			UE_LOG(LogSuperManager, Log,
			       TEXT("UQuickAssetAction::AddPrefixes — %s already has prefix %s, skipping."),
			       *ObjectName, **Prefix);
			continue;
		}

		// Material instances inherit from UMaterial, so they may already carry "M_" or "_Inst".
		// Strip those before applying the "MI_" prefix to produce a clean name.
		if (SelectedObject->IsA<UMaterialInstanceConstant>())
		{
			ObjectName.RemoveFromStart(TEXT("M_"));
			ObjectName.RemoveFromEnd(TEXT("_Inst"));
		}

		const FString NewName = *Prefix + ObjectName;
		UEditorUtilityLibrary::RenameAsset(SelectedObject, NewName);
		++RenamedCount;
	}

	if (RenamedCount > 0)
	{
		SuperManagerUtils::ShowNotifyInfo(
			TEXT("Successfully renamed ") + FString::FromInt(RenamedCount) + TEXT(" assets."));
	}
}

void UQuickAssetAction::RemoveUnusedAssets()
{
	// Fix redirectors first — stale redirectors can inflate reference counts
	// and cause actually unused assets to appear as referenced.
	FixUpRedirectors();

	const TArray<FAssetData> SelectedAssetsData = UEditorUtilityLibrary::GetSelectedAssetData();
	if (SelectedAssetsData.IsEmpty())
	{
		SuperManagerUtils::ShowNotifyInfo(TEXT("No assets selected."));
		return;
	}

	TArray<FAssetData> UnusedAssetsData;
	for (const FAssetData& AssetData : SelectedAssetsData)
	{
		const TArray<FString> Referencers =
			UEditorAssetLibrary::FindPackageReferencersForAsset(AssetData.ObjectPath.ToString());

		if (Referencers.IsEmpty())
		{
			UnusedAssetsData.Add(AssetData);
		}
	}

	if (UnusedAssetsData.IsEmpty())
	{
		SuperManagerUtils::ShowMsgDialog(EAppMsgType::Ok,
		                                 TEXT("No unused assets found in the current selection."),
		                                 /*bShowMsgAsWarning=*/false);
		return;
	}

	const int32 DeletedCount = ObjectTools::DeleteAssets(UnusedAssetsData);
	if (DeletedCount > 0)
	{
		SuperManagerUtils::ShowNotifyInfo(
			TEXT("Successfully deleted ") + FString::FromInt(DeletedCount) + TEXT(" unused assets."));
	}
}

void UQuickAssetAction::FixUpRedirectors()
{
	FAssetRegistryModule& AssetRegistryModule =
		FModuleManager::Get().LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	// Filter for all ObjectRedirectors under /Game, recursively.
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
