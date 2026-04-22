#pragma once

#include "CoreMinimal.h"
#include "AssetActionUtility.h"
#include "Blueprint/UserWidget.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Texture.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "NiagaraEmitter.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundWave.h"
#include "QuickAssetAction.generated.h"

/**
 * @class UQuickAssetAction
 *
 * An AssetActionUtility that adds batch operations to the right-click context menu
 * in the Content Browser when one or more assets are selected.
 *
 * All UFUNCTION(CallInEditor) methods appear as named buttons in the Details panel
 * when this utility is open as an Editor Utility Blueprint, and as context menu entries
 * when assets are right-clicked in the Content Browser.
 *
 * Supported operations:
 *   - DuplicateAssets: Creates N copies of each selected asset with a numeric suffix.
 *   - AddPrefixes:     Renames selected assets to include the standard naming prefix
 *                      for their class (e.g. SM_, T_, M_), based on PrefixMap.
 *   - RemoveUnusedAssets: Deletes selected assets that have zero package referencers.
 */
UCLASS()
class SUPERMANAGER_API UQuickAssetAction : public UAssetActionUtility
{
	GENERATED_BODY()

public:
	/**
	 * Duplicates each selected asset AssetCount times, appending "_1", "_2", … to the name.
	 * Saved duplicates are immediately written to disk.
	 *
	 * @param AssetCount  Number of copies to create per selected asset. Must be > 0.
	 */
	UFUNCTION(CallInEditor)
	void DuplicateAssets(int32 AssetCount);

	/**
	 * Renames selected assets by prepending the standard class prefix defined in PrefixMap.
	 * Assets that already carry the correct prefix are skipped with a log message.
	 * Material instances have "M_" and "_Inst" stripped before the "MI_" prefix is applied.
	 */
	UFUNCTION(CallInEditor)
	void AddPrefixes();

	/**
	 * Finds and deletes selected assets that are not referenced by any other package.
	 * Runs FixUpRedirectors first to ensure reference counts are accurate.
	 */
	UFUNCTION(CallInEditor)
	void RemoveUnusedAssets();

private:
	/**
	 * Fixes all ObjectRedirectors under /Game recursively before any reference-count check.
	 * This is necessary because stale redirectors can make an asset appear referenced
	 * when it is effectively unused.
	 */
	void FixUpRedirectors();

	/**
	 * Maps asset classes to their canonical naming prefix.
	 * Used by AddPrefixes() to determine the correct prefix for each selected asset.
	 *
	 * Key:   UClass pointer (obtained via UClass::StaticClass())
	 * Value: Prefix string including the trailing underscore (e.g. "SM_", "T_")
	 */
	TMap<UClass*, FString> PrefixMap =
	{
		{ UBlueprint::StaticClass(),              TEXT("BP_") },
		{ UStaticMesh::StaticClass(),             TEXT("SM_") },
		{ UMaterial::StaticClass(),               TEXT("M_")  },
		{ UMaterialInstanceConstant::StaticClass(),TEXT("MI_") },
		{ UMaterialFunctionInterface::StaticClass(),TEXT("MF_")},
		{ UParticleSystem::StaticClass(),         TEXT("PS_") },
		{ USoundCue::StaticClass(),               TEXT("SC_") },
		{ USoundWave::StaticClass(),              TEXT("SW_") },
		{ UTexture::StaticClass(),                TEXT("T_")  },
		{ UTexture2D::StaticClass(),              TEXT("T_")  },
		{ UUserWidget::StaticClass(),             TEXT("WBP_")},
		{ USkeletalMeshComponent::StaticClass(),  TEXT("SK_") },
		{ UNiagaraSystem::StaticClass(),          TEXT("NS_") },
		{ UNiagaraEmitter::StaticClass(),         TEXT("NE_") }
	};
};
