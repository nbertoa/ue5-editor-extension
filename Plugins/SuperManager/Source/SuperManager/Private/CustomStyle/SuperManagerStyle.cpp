#include "CustomStyle/SuperManagerStyle.h"

#include "Interfaces/IPluginManager.h"
#include "Styling/SlateStyleRegistry.h"
#include "Styling/StyleColors.h"
#include "Utils/SuperManagerUtils.h"

// ─── Static member definitions ───────────────────────────────────────────────
// These match the FName constants declared in the header.
// Dot-separated names follow Unreal's own style naming convention: "System.Action".

FName FSuperManagerStyle::StyleSetName                   = FName("SuperManagerStyle");
FName FSuperManagerStyle::DeleteUnusedAssetsPropertyName = FName("ContentBrowser.DeleteUnusedAssets");
FName FSuperManagerStyle::DeleteEmptyFoldersPropertyName = FName("ContentBrowser.DeleteEmptyFolders");
FName FSuperManagerStyle::AdvancedDeletionPropertyName   = FName("ContentBrowser.AdvancedDeletion");
FName FSuperManagerStyle::LockActorsPropertyName         = FName("LevelEditor.LockActors");
FName FSuperManagerStyle::UnlockActorsPropertyName       = FName("LevelEditor.UnlockActors");
FName FSuperManagerStyle::SelectionLockPropertyName      = FName("SceneOutliner.SelectionLock");
TSharedPtr<FSlateStyleSet> FSuperManagerStyle::SlateStyleSet = nullptr;

// ─── Public API ──────────────────────────────────────────────────────────────

void FSuperManagerStyle::InitializeIcons()
{
	// Guard against double-initialization (e.g., if the module is somehow reloaded).
	if (!SlateStyleSet.IsValid())
	{
		SlateStyleSet = CreateSlateStyleSet();
		FSlateStyleRegistry::RegisterSlateStyle(*SlateStyleSet);
	}
}

void FSuperManagerStyle::ShutDown()
{
	if (SlateStyleSet.IsValid())
	{
		FSlateStyleRegistry::UnRegisterSlateStyle(*SlateStyleSet);
		SlateStyleSet.Reset();
	}
}

// ─── Private implementation ───────────────────────────────────────────────────

TSharedRef<FSlateStyleSet> FSuperManagerStyle::CreateSlateStyleSet()
{
	TSharedRef<FSlateStyleSet> CustomStyleSet = MakeShareable(new FSlateStyleSet(StyleSetName));

	// Locate the plugin's Resources/ directory so we can reference PNG files by absolute path.
	// IPluginManager is the authoritative source for a plugin's base directory at runtime.
	const TSharedPtr<IPlugin> SuperManagerPlugin = IPluginManager::Get().FindPlugin(TEXT("SuperManager"));
	if (!ensureMsgf(SuperManagerPlugin.IsValid(), TEXT("FSuperManagerStyle: SuperManager plugin not found — icons will be missing.")))
	{
		return CustomStyleSet;
	}

	const FString IconDirectory = SuperManagerPlugin->GetBaseDir() / TEXT("Resources");
	CustomStyleSet->SetContentRoot(IconDirectory);

	// All menu icons are 16×16 px to match Unreal's standard toolbar/menu icon size.
	const FVector2D IconSize(16.0f, 16.0f);

	// ── Content Browser icons ────────────────────────────────────────────────

	CustomStyleSet->Set(
		DeleteUnusedAssetsPropertyName,
		new FSlateImageBrush(IconDirectory / TEXT("DeleteUnusedAsset.png"), IconSize));

	CustomStyleSet->Set(
		DeleteEmptyFoldersPropertyName,
		new FSlateImageBrush(IconDirectory / TEXT("DeleteEmptyFolders.png"), IconSize));

	CustomStyleSet->Set(
		AdvancedDeletionPropertyName,
		new FSlateImageBrush(IconDirectory / TEXT("AdvancedDeletion.png"), IconSize));

	// ── Level Editor icons ───────────────────────────────────────────────────

	// Both Lock and Unlock share the same PNG; colour tinting distinguishes them in context.
	CustomStyleSet->Set(
		LockActorsPropertyName,
		new FSlateImageBrush(IconDirectory / TEXT("SelectionLock.png"), IconSize));

	CustomStyleSet->Set(
		UnlockActorsPropertyName,
		new FSlateImageBrush(IconDirectory / TEXT("SelectionLock.png"), IconSize));

	// ── Scene Outliner toggle button style ───────────────────────────────────
	// The outliner column uses a ToggleButton-style SCheckBox, so it needs a full
	// FCheckBoxStyle with separate brushes for each checked/unchecked/hovered/pressed state.
	// FStyleColors provides theme-aware colours that respect the user's editor colour scheme.

	const FString LockIconPath = IconDirectory / TEXT("SelectionLockNew.png");

	const FCheckBoxStyle SelectionLockToggleButtonStyle = FCheckBoxStyle()
		.SetCheckBoxType(ESlateCheckBoxType::ToggleButton)
		.SetPadding(FMargin(10.0f))
		// Unchecked states — actor is selectable
		.SetUncheckedImage       (FSlateImageBrush(LockIconPath, IconSize, FStyleColors::White25))
		.SetUncheckedHoveredImage(FSlateImageBrush(LockIconPath, IconSize, FStyleColors::AccentBlue))
		.SetUncheckedPressedImage(FSlateImageBrush(LockIconPath, IconSize, FStyleColors::Foreground))
		// Checked states — actor selection is locked
		.SetCheckedImage         (FSlateImageBrush(LockIconPath, IconSize, FStyleColors::Foreground))
		.SetCheckedHoveredImage  (FSlateImageBrush(LockIconPath, IconSize, FStyleColors::AccentBlack))
		.SetCheckedPressedImage  (FSlateImageBrush(LockIconPath, IconSize, FStyleColors::AccentGray));

	CustomStyleSet->Set(SelectionLockPropertyName, SelectionLockToggleButtonStyle);

	return CustomStyleSet;
}
