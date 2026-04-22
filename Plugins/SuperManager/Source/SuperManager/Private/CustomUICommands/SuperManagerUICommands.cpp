#include "CustomUICommands/SuperManagerUICommands.h"

// LOCTEXT_NAMESPACE must be defined once per translation unit and undefined at the end.
// The original code incorrectly redefined it at the bottom — that redundant line is removed here.
#define LOCTEXT_NAMESPACE "FSuperManagerModule"

FSuperManagerUICommands::FSuperManagerUICommands()
	: TCommands<FSuperManagerUICommands>(
		  TEXT("SuperManager"),                                    // Context name used internally
		  FText::FromString(TEXT("Super Manager UI Commands")),    // Human-readable context label
		  NAME_None,                                               // No parent context
		  TEXT("SuperManager")                                     // Style set name for icons
	  )
{
}

void FSuperManagerUICommands::RegisterCommands()
{
	// Lock Actor Selection — Alt + W
	// Once triggered, the actor can no longer be picked in the viewport or the Scene Outliner.
	UI_COMMAND(LockActorSelection,
	           "Lock Actor Selection",
	           "Lock actor selection in level, once triggered, actor can no longer be selected",
	           EUserInterfaceActionType::Button,
	           FInputChord(EKeys::W, EModifierKey::Alt));

	// Unlock Actor Selection — Alt + Shift + W
	// Removes the selection lock from ALL locked actors in the current level at once.
	UI_COMMAND(UnlockActorSelection,
	           "Unlock Actor Selection",
	           "Remove selection lock on all actors",
	           EUserInterfaceActionType::Button,
	           FInputChord(EKeys::W, EModifierKey::Alt | EModifierKey::Shift));
}

#undef LOCTEXT_NAMESPACE
