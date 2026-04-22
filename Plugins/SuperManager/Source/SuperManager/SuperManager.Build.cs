// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.IO;

public class SuperManager : ModuleRules
{
	public SuperManager(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		// Blutility's Private headers are not publicly exported by Epic.
		// We need direct access to UAssetActionUtility and UEditorUtilityWidget internals,
		// so we pull in the engine source path manually.
		PublicIncludePaths.AddRange(new string[]
		{
			Path.GetFullPath(Target.RelativeEnginePath) + "/Source/Editor/Blutility/Private"
		});

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"AssetTools",          // IAssetTools::FixupReferencers, asset operations
			"Blutility",           // UAssetActionUtility, UEditorUtilityWidget base classes
			"ContentBrowser",      // FContentBrowserModule, path view context menu extenders
			"Core",
			"EditorScriptingUtilities", // UEditorAssetLibrary (DuplicateAsset, ListAssets, etc.)
			"InputCore",           // EKeys, EModifierKey — needed for FInputChord in UI commands
			"Niagara",             // UNiagaraSystem, UNiagaraEmitter — used in QuickAssetAction prefix map
			"Projects",            // IPluginManager — used by SuperManagerStyle to locate Resources/
			"SceneOutliner",       // ISceneOutlinerColumn, FSceneOutlinerModule — outliner column extension
			"UMG",                 // UUserWidget — included in QuickAssetAction prefix map
			"UnrealEd",            // FAssetRegistryModule, ObjectTools, UEditorActorSubsystem, FGlobalTabmanager
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"CoreUObject",
			"Engine",
			"Slate",               // Slate widget framework (SCompoundWidget, SListView, etc.)
			"SlateCore",           // FSlateFontInfo, FSlateStyleSet, FSlateStyleRegistry
		});
	}
}
