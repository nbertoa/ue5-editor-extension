#pragma once

#include "CoreMinimal.h"
#include "EditorUtilityWidget.h"
#include "QuickActorActionsWidget.generated.h"

/**
 * @enum E_DuplicationAxis
 *
 * Defines the world axis along which duplicated actors are offset.
 * Exposed to Blueprints so designers can select the axis from a dropdown in the widget.
 */
UENUM(BlueprintType)
enum class E_DuplicationAxis : uint8
{
	EDA_XAxis UMETA(DisplayName = "X Axis"),
	EDA_YAxis UMETA(DisplayName = "Y Axis"),
	EDA_ZAxis UMETA(DisplayName = "Z Axis"),
	EDA_MAX   UMETA(DisplayName = "Default Max")
};

/**
 * @struct FRandomActorRotation
 *
 * Per-axis rotation randomization settings for UQuickActorActionsWidget::RandomizeActorTransform().
 * Each axis has an independent enable flag and min/max range in degrees.
 * EditCondition metadata hides the range fields when the axis is disabled, keeping the UI clean.
 */
USTRUCT(BlueprintType)
struct FRandomActorRotation
{
	GENERATED_BODY()

	// ── Yaw (Z-axis rotation) ──────────────────────────────────────────────

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomActorRotation")
	bool bRandomizeYaw = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomActorRotation",
	          meta = (EditCondition = "bRandomizeYaw"))
	float MinYaw = -45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomActorRotation",
	          meta = (EditCondition = "bRandomizeYaw"))
	float MaxYaw = 45.0f;

	// ── Pitch (Y-axis rotation) ────────────────────────────────────────────

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomActorRotation")
	bool bRandomizePitch = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomActorRotation",
	          meta = (EditCondition = "bRandomizePitch"))
	float MinPitch = -45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomActorRotation",
	          meta = (EditCondition = "bRandomizePitch"))
	float MaxPitch = 45.0f;

	// ── Roll (X-axis rotation) ─────────────────────────────────────────────

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomActorRotation")
	bool bRandomizeRoll = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomActorRotation",
	          meta = (EditCondition = "bRandomizeRoll"))
	float MinRoll = -45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomActorRotation",
	          meta = (EditCondition = "bRandomizeRoll"))
	float MaxRoll = 45.0f;
};

/**
 * @class UQuickActorActionsWidget
 *
 * An Editor Utility Widget that provides batch actor operations directly from the Unreal Editor UI.
 *
 * Three operation categories:
 *
 *   1. ActorBatchSelection — selects all level actors whose label contains the same base name
 *      as the currently selected actor (strips the last 4 characters, typically "_001").
 *
 *   2. ActorBatchDuplication — duplicates the selected actor(s) N times along a chosen world
 *      axis, spacing each copy by OffsetDistance units.
 *
 *   3. RandomizeActorTransform — applies random yaw/pitch/roll, uniform scale, and XY location
 *      offsets to selected actors based on the FRandomActorRotation settings and scale/offset ranges.
 *
 * The widget uses UEditorActorSubsystem, which is lazily resolved on first use via
 * GetEditorActorSubsystem() and cached in EditorActorSubsystem.
 */
UCLASS()
class SUPERMANAGER_API UQuickActorActionsWidget : public UEditorUtilityWidget
{
	GENERATED_BODY()

public:
	// ── Public Blueprint-callable operations ──────────────────────────────

	/** Selects all actors in the level that share a base name with the currently selected actor. */
	UFUNCTION(BlueprintCallable, Category = "ActorBatchSelection")
	void SelectAllActorsWithSimilarName();

	/** Duplicates selected actors DuplicateCount times along AxisForDuplication. */
	UFUNCTION(BlueprintCallable, Category = "ActorBatchDuplication")
	void DuplicateActors();

	/** Randomizes the transform of selected actors according to the configured settings. */
	UFUNCTION(BlueprintCallable, Category = "RandomizeActorTransform")
	void RandomizeActorTransform();

private:
	// ── Subsystem ─────────────────────────────────────────────────────────

	/** Cached pointer to UEditorActorSubsystem. Raw pointer is fine here — the subsystem
	 *  outlives the widget and is not owned by this class. */
	TObjectPtr<UEditorActorSubsystem> EditorActorSubsystem{ nullptr };

	/**
	 * Lazily resolves and caches UEditorActorSubsystem on the first call.
	 * @return True if the subsystem is available and ready to use.
	 */
	bool GetEditorActorSubsystem();

	// ── ActorBatchSelection ───────────────────────────────────────────────

	/** String comparison mode for name matching. IgnoreCase by default. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActorBatchSelection",
	          meta = (AllowPrivateAccess = "true"))
	TEnumAsByte<ESearchCase::Type> SearchCase = ESearchCase::IgnoreCase;

	/**
	 * Internal implementation: iterates all level actors and selects those whose label
	 * contains NameToSearch under the configured SearchCase.
	 *
	 * @param NameToSearch  The base name string to match against actor labels.
	 * @return              The number of actors successfully selected.
	 */
	int32 SelectAllActorsWithSimilarName(const FString& NameToSearch);

	// ── ActorBatchDuplication ─────────────────────────────────────────────

	/** World axis along which duplicated actors are offset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActorBatchDuplication",
	          meta = (AllowPrivateAccess = "true"))
	E_DuplicationAxis AxisForDuplication = E_DuplicationAxis::EDA_XAxis;

	/** Number of copies to create per selected actor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActorBatchDuplication",
	          meta = (AllowPrivateAccess = "true"))
	int32 DuplicateCount = 5;

	/** World-space distance between each successive duplicate, in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ActorBatchDuplication",
	          meta = (AllowPrivateAccess = "true"))
	float OffsetDistance = 300.0f;

	/**
	 * Duplicates a single actor DuplicateCount times, applying cumulative world offsets.
	 *
	 * @param Actor  The source actor to duplicate. Must be valid.
	 * @return       The number of copies successfully created.
	 */
	int32 DuplicateActor(AActor* Actor);

	/**
	 * Applies a world offset to a duplicated actor along AxisForDuplication.
	 *
	 * @param Actor               The actor to move.
	 * @param WorldOffsetDistance Signed distance along the selected axis, in centimeters.
	 */
	void AddWorldOffsetToDuplicatedActor(AActor* Actor, float WorldOffsetDistance);

	// ── ActorBatchRandomizeTransform ──────────────────────────────────────

	/** Per-axis rotation randomization configuration. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomizeActorTransform",
	          meta = (AllowPrivateAccess = "true"))
	FRandomActorRotation RandomActorRotation;

	/** Whether to randomize the uniform scale of selected actors. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomizeActorTransform",
	          meta = (AllowPrivateAccess = "true"))
	bool bRandomizeScale = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomizeActorTransform",
	          meta = (EditCondition = "bRandomizeScale", AllowPrivateAccess = "true"))
	float MinScale = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomizeActorTransform",
	          meta = (EditCondition = "bRandomizeScale", AllowPrivateAccess = "true"))
	float MaxScale = 1.2f;

	/** Whether to apply a random XY world offset to each selected actor's location. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomizeActorTransform",
	          meta = (AllowPrivateAccess = "true"))
	bool bRandomizeLocationOffset = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomizeActorTransform",
	          meta = (EditCondition = "bRandomizeLocationOffset", AllowPrivateAccess = "true"))
	float MinLocationOffset = -50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RandomizeActorTransform",
	          meta = (EditCondition = "bRandomizeLocationOffset", AllowPrivateAccess = "true"))
	float MaxLocationOffset = 50.0f;

	/** Dispatches rotation, scale, and location randomization for a single actor. */
	void RandomizeActorTransform(AActor* Actor);

	/** Applies random yaw/pitch/roll deltas to an actor based on RandomActorRotation settings. */
	void RandomizeActorRotation(AActor* Actor);

	/** Applies a random uniform scale to an actor within [MinScale, MaxScale]. */
	void RandomizeActorScale(AActor* Actor);

	/** Applies a random XY world offset to an actor within [MinLocationOffset, MaxLocationOffset]. */
	void RandomizeActorLocationOffset(AActor* Actor);
};
