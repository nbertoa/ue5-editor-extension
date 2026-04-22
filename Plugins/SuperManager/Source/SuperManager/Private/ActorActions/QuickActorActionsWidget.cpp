#include "ActorActions/QuickActorActionsWidget.h"

#include "Subsystems/EditorActorSubsystem.h"
#include "Utils/SuperManagerUtils.h"

bool UQuickActorActionsWidget::GetEditorActorSubsystem()
{
	if (!IsValid(EditorActorSubsystem))
	{
		EditorActorSubsystem = GEditor->GetEditorSubsystem<UEditorActorSubsystem>();
	}

	if (!IsValid(EditorActorSubsystem))
	{
		UE_LOG(LogSuperManager, Error,
		       TEXT("UQuickActorActionsWidget: UEditorActorSubsystem could not be resolved."));
	}

	return IsValid(EditorActorSubsystem);
}

// ─── ActorBatchSelection ──────────────────────────────────────────────────────

void UQuickActorActionsWidget::SelectAllActorsWithSimilarName()
{
	if (!GetEditorActorSubsystem())
	{
		return;
	}

	TArray<AActor*> SelectedActors = EditorActorSubsystem->GetSelectedLevelActors();

	if (SelectedActors.IsEmpty())
	{
		SuperManagerUtils::ShowNotifyInfo(TEXT("No actor selected."));
		return;
	}

	if (SelectedActors.Num() > 1)
	{
		SuperManagerUtils::ShowNotifyInfo(TEXT("Please select only one actor to use as the name reference."));
		return;
	}

	// Strip the last 4 characters to remove Unreal's auto-appended numeric suffix (e.g. "_001").
	const FString SelectedActorName = SelectedActors[0]->GetActorLabel();
	const FString NameToSearch      = SelectedActorName.LeftChop(4);

	const int32 SelectionCounter = SelectAllActorsWithSimilarName(NameToSearch);

	if (SelectionCounter > 0)
	{
		SuperManagerUtils::ShowNotifyInfo(
			TEXT("Successfully selected ") + FString::FromInt(SelectionCounter) + TEXT(" actors."));
	}
	else
	{
		SuperManagerUtils::ShowNotifyInfo(TEXT("No actor with a similar name was found."));
	}
}

int32 UQuickActorActionsWidget::SelectAllActorsWithSimilarName(const FString& NameToSearch)
{
	check(IsValid(EditorActorSubsystem));

	int32 SelectionCounter = 0;

	for (AActor* Actor : EditorActorSubsystem->GetAllLevelActors())
	{
		if (!IsValid(Actor))
		{
			continue;
		}

		if (Actor->GetActorLabel().Contains(NameToSearch, SearchCase))
		{
			EditorActorSubsystem->SetActorSelectionState(Actor, /*bSelected=*/true);
			++SelectionCounter;
		}
	}

	return SelectionCounter;
}

// ─── ActorBatchDuplication ────────────────────────────────────────────────────

void UQuickActorActionsWidget::DuplicateActors()
{
	if (!GetEditorActorSubsystem())
	{
		return;
	}

	if (DuplicateCount <= 0 || FMath::IsNearlyZero(OffsetDistance))
	{
		SuperManagerUtils::ShowNotifyInfo(
			TEXT("Please set a valid duplicate count (> 0) and a non-zero offset distance."));
		return;
	}

	TArray<AActor*> SelectedActors = EditorActorSubsystem->GetSelectedLevelActors();
	if (SelectedActors.IsEmpty())
	{
		SuperManagerUtils::ShowNotifyInfo(TEXT("No actor selected."));
		return;
	}

	int32 TotalDuplicated = 0;
	for (AActor* SelectedActor : SelectedActors)
	{
		TotalDuplicated += DuplicateActor(SelectedActor);
	}

	if (TotalDuplicated > 0)
	{
		SuperManagerUtils::ShowNotifyInfo(
			TEXT("Successfully duplicated ") + FString::FromInt(TotalDuplicated) + TEXT(" actors."));
	}
}

int32 UQuickActorActionsWidget::DuplicateActor(AActor* Actor)
{
	if (!IsValid(Actor))
	{
		UE_LOG(LogSuperManager, Warning,
		       TEXT("UQuickActorActionsWidget::DuplicateActor — received an invalid actor pointer."));
		return 0;
	}

	int32 DuplicationCounter = 0;

	for (int32 i = 0; i < DuplicateCount; ++i)
	{
		AActor* DuplicatedActor = EditorActorSubsystem->DuplicateActor(Actor, Actor->GetWorld());
		if (!IsValid(DuplicatedActor))
		{
			UE_LOG(LogSuperManager, Warning,
			       TEXT("UQuickActorActionsWidget::DuplicateActor — duplication %d of %s returned null."),
			       i + 1, *Actor->GetActorLabel());
			continue;
		}

		// Cumulative offset: each copy is placed one additional OffsetDistance further along the axis.
		const float WorldOffsetDistance = static_cast<float>(i + 1) * OffsetDistance;
		AddWorldOffsetToDuplicatedActor(DuplicatedActor, WorldOffsetDistance);

		EditorActorSubsystem->SetActorSelectionState(DuplicatedActor, /*bSelected=*/true);
		++DuplicationCounter;
	}

	return DuplicationCounter;
}

void UQuickActorActionsWidget::AddWorldOffsetToDuplicatedActor(AActor* Actor,
                                                               const float WorldOffsetDistance)
{
	if (!IsValid(Actor))
	{
		return;
	}

	FVector WorldOffset(0.0f, 0.0f, 0.0f);

	switch (AxisForDuplication)
	{
	case E_DuplicationAxis::EDA_XAxis: WorldOffset.X = WorldOffsetDistance; break;
	case E_DuplicationAxis::EDA_YAxis: WorldOffset.Y = WorldOffsetDistance; break;
	case E_DuplicationAxis::EDA_ZAxis: WorldOffset.Z = WorldOffsetDistance; break;
	default:                                                                  break;
	}

	Actor->AddActorWorldOffset(WorldOffset);
}

// ─── ActorBatchRandomizeTransform ─────────────────────────────────────────────

void UQuickActorActionsWidget::RandomizeActorTransform()
{
	if (!GetEditorActorSubsystem())
	{
		return;
	}

	// BUG FIX: The original condition used && between all flags, which meant it evaluated to true
	// (block the operation) only when ALL were false simultaneously — i.e. it was inverted.
	// The correct logic: block the operation if NONE of the randomization criteria are enabled.
	const bool bNoRandomizationEnabled =
		!RandomActorRotation.bRandomizeYaw   &&
		!RandomActorRotation.bRandomizePitch &&
		!RandomActorRotation.bRandomizeRoll  &&
		!bRandomizeScale                     &&
		!bRandomizeLocationOffset;

	if (bNoRandomizationEnabled)
	{
		SuperManagerUtils::ShowNotifyInfo(TEXT("No randomization option is enabled. Please enable at least one."));
		return;
	}

	TArray<AActor*> SelectedActors = EditorActorSubsystem->GetSelectedLevelActors();
	if (SelectedActors.IsEmpty())
	{
		SuperManagerUtils::ShowNotifyInfo(TEXT("No actor selected."));
		return;
	}

	for (AActor* Actor : SelectedActors)
	{
		RandomizeActorTransform(Actor);
	}

	SuperManagerUtils::ShowNotifyInfo(
		TEXT("Randomized transform on ") + FString::FromInt(SelectedActors.Num()) + TEXT(" actors."));
}

void UQuickActorActionsWidget::RandomizeActorTransform(AActor* Actor)
{
	RandomizeActorRotation(Actor);
	RandomizeActorScale(Actor);
	RandomizeActorLocationOffset(Actor);
}

void UQuickActorActionsWidget::RandomizeActorRotation(AActor* Actor)
{
	if (!IsValid(Actor))
	{
		return;
	}

	FRotator RotationToAdd(0.0f, 0.0f, 0.0f);

	if (RandomActorRotation.bRandomizeYaw)
	{
		RotationToAdd.Yaw = FMath::RandRange(RandomActorRotation.MinYaw, RandomActorRotation.MaxYaw);
	}
	if (RandomActorRotation.bRandomizePitch)
	{
		RotationToAdd.Pitch = FMath::RandRange(RandomActorRotation.MinPitch, RandomActorRotation.MaxPitch);
	}
	if (RandomActorRotation.bRandomizeRoll)
	{
		RotationToAdd.Roll = FMath::RandRange(RandomActorRotation.MinRoll, RandomActorRotation.MaxRoll);
	}

	Actor->AddActorWorldRotation(RotationToAdd);
}

void UQuickActorActionsWidget::RandomizeActorScale(AActor* Actor)
{
	if (!IsValid(Actor) || !bRandomizeScale)
	{
		return;
	}

	// Uniform scale — the same value is applied to all three axes to avoid non-uniform distortion.
	const float RandomScale = FMath::RandRange(MinScale, MaxScale);
	Actor->SetActorScale3D(FVector(RandomScale));
}

void UQuickActorActionsWidget::RandomizeActorLocationOffset(AActor* Actor)
{
	if (!IsValid(Actor) || !bRandomizeLocationOffset)
	{
		return;
	}

	// Apply the same random offset to both X and Y; Z is intentionally left unchanged
	// to avoid floating actors above or sinking them below the ground plane.
	const float RandomOffset = FMath::RandRange(MinLocationOffset, MaxLocationOffset);
	Actor->AddActorWorldOffset(FVector(RandomOffset, RandomOffset, 0.0f));
}
