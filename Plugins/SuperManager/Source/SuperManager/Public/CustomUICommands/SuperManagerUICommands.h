#pragma once

#include "Framework/Commands/Commands.h"

/**
 * @class FSuperManagerUICommands
 *
 * Registers all keyboard shortcuts and UI command bindings for the SuperManager plugin.
 *
 * This class follows the TCommands CRTP pattern that Unreal uses for its own editor commands.
 * Commands registered here can be bound to actual C++ callbacks in FSuperManagerModule
 * via an FUICommandList, and they are automatically surfaced in the editor's Keyboard Shortcuts
 * settings panel so users can remap them.
 *
 * Hotkeys registered:
 *   - Lock Actor Selection:   Alt + W
 *   - Unlock Actor Selection: Alt + Shift + W
 */
class FSuperManagerUICommands : public TCommands<FSuperManagerUICommands>
{
public:
	FSuperManagerUICommands();

	// ~ TCommands interface
	virtual void RegisterCommands() override;
	// ~ End TCommands interface

	/** Locks the selected actor(s) so they can no longer be picked in the viewport. */
	TSharedPtr<FUICommandInfo> LockActorSelection;

	/** Removes the selection lock from all locked actors in the level. */
	TSharedPtr<FUICommandInfo> UnlockActorSelection;
};
