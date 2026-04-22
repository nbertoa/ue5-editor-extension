#include "CustomOutlinerColumn/OutlinerSelectionLockColumn.h"

#include "ActorTreeItem.h"
#include "CustomStyle/SuperManagerStyle.h"
#include "SuperManager.h"
#include "Utils/SuperManagerUtils.h"

// The column ID string — defined once as a local constant to avoid magic strings
// scattered across both GetColumnID() and GetID().
static const FName SelectionLockColumnName(TEXT("SelectionLock"));

FOutlinerSelectionLockColumn::FOutlinerSelectionLockColumn(ISceneOutliner& SceneOutliner)
{
	// SceneOutliner reference is available here if the column ever needs to call
	// SceneOutliner.FullRefresh() directly (currently handled by the module instead).
}

FName FOutlinerSelectionLockColumn::GetColumnID()
{
	return SelectionLockColumnName;
}

FName FOutlinerSelectionLockColumn::GetID()
{
	return SelectionLockColumnName;
}

SHeaderRow::FColumn::FArguments FOutlinerSelectionLockColumn::ConstructHeaderRowColumn()
{
	const TSharedRef<FSlateStyleSet> StyleSet = FSuperManagerStyle::GetSlateStyleSet();
	const FSlateBrush* HeaderBrush = StyleSet->GetBrush(FSuperManagerStyle::GetSelectionLockPropertyName());

	return SHeaderRow::Column(GetColumnID())
		.FixedWidth(24.0f)
		.HAlignHeader(HAlign_Center)
		.VAlignHeader(VAlign_Center)
		.HAlignCell(HAlign_Center)
		.VAlignCell(VAlign_Center)
		.DefaultTooltip(FText::FromString(TEXT("Actor Selection Lock — click to lock/unlock actor selection")))
		[
			SNew(SImage)
				.ColorAndOpacity(FSlateColor::UseForeground())
				.Image(HeaderBrush)
		];
}

const TSharedRef<SWidget>
FOutlinerSelectionLockColumn::ConstructRowWidget(FSceneOutlinerTreeItemRef TreeItem,
                                                 const STableRow<FSceneOutlinerTreeItemPtr>& Row)
{
	// Only actor tree items carry an AActor pointer — folders, components, etc. return null here.
	FActorTreeItem* ActorTreeItem = TreeItem->CastTo<FActorTreeItem>();

	if (!ActorTreeItem || !ActorTreeItem->IsValid())
	{
		// Return an invisible null widget rather than crashing; non-actor rows have no lock state.
		return SNullWidget::NullWidget;
	}

	// Query the module for the current lock state so the checkbox renders correctly on first paint.
	FSuperManagerModule& SuperManagerModule =
		FModuleManager::LoadModuleChecked<FSuperManagerModule>(TEXT("SuperManager"));

	const bool bIsLocked = SuperManagerModule.IsActorSelectionLocked(ActorTreeItem->Actor.Get());
	const ECheckBoxState InitialState = bIsLocked ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;

	// Retrieve the FCheckBoxStyle registered in FSuperManagerStyle.
	// This gives us distinct brushes for locked/unlocked/hovered states.
	const TSharedRef<FSlateStyleSet> StyleSet = FSuperManagerStyle::GetSlateStyleSet();
	const FCheckBoxStyle& ToggleButtonStyle =
		StyleSet->GetWidgetStyle<FCheckBoxStyle>(FSuperManagerStyle::GetSelectionLockPropertyName());

	return SNew(SCheckBox)
		.Visibility(EVisibility::Visible)
		.Type(ESlateCheckBoxType::ToggleButton)
		.Style(&ToggleButtonStyle)
		.HAlign(HAlign_Center)
		.IsChecked(InitialState)
		// Bind to the corrected callback name (original had a typo: OnRowWdigetCheckStateChanged)
		.OnCheckStateChanged(this,
		                     &FOutlinerSelectionLockColumn::OnRowWidgetCheckStateChanged,
		                     ActorTreeItem->Actor);
}

void FOutlinerSelectionLockColumn::OnRowWidgetCheckStateChanged(ECheckBoxState NewState,
                                                                TWeakObjectPtr<AActor> CorrespondingActor)
{
	// Guard against the actor being garbage collected between the click and this callback.
	if (!CorrespondingActor.IsValid())
	{
		UE_LOG(LogSuperManager, Warning,
		       TEXT("FOutlinerSelectionLockColumn: Actor is no longer valid when processing lock state change."));
		return;
	}

	FSuperManagerModule& SuperManagerModule =
		FModuleManager::LoadModuleChecked<FSuperManagerModule>(TEXT("SuperManager"));

	switch (NewState)
	{
	case ECheckBoxState::Checked:
		SuperManagerModule.ProcessLockingForOutliner(CorrespondingActor.Get(), /*bShouldLock=*/true);
		break;

	case ECheckBoxState::Unchecked:
		SuperManagerModule.ProcessLockingForOutliner(CorrespondingActor.Get(), /*bShouldLock=*/false);
		break;

	case ECheckBoxState::Undetermined:
		// Not used in this toggle button setup — no action needed.
		break;

	default:
		break;
	}
}
