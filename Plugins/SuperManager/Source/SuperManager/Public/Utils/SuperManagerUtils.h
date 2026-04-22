#pragma once

#include "CoreMinimal.h"
#include "Logging/LogMacros.h"

/** Custom log category for all SuperManager plugin systems. Never use LogTemp in this plugin. */
DECLARE_LOG_CATEGORY_EXTERN(LogSuperManager, Log, All);

/**
 * @namespace SuperManagerUtils
 *
 * Stateless utility functions shared across all SuperManager plugin subsystems.
 *
 * Design note: These are free functions in a namespace rather than a UObject utility class
 * because they have no state and do not need UE's reflection system. This keeps them
 * lightweight and callable from both editor module code and Slate widget code without
 * any dependency on a particular UObject lifetime.
 */
namespace SuperManagerUtils
{
	/**
	 * Prints a message both to the viewport debug overlay and to the Output Log.
	 *
	 * @param Msg    The message string to display.
	 * @param Color  The color of the on-screen message. Defaults to a random color.
	 * @param Key    The message key. Use -1 to always add a new line; use a fixed value
	 *               to overwrite a previous message with the same key.
	 */
	void Print(const FString& Msg,
	           const FColor& Color = FColor::MakeRandomColor(),
	           int32 Key = -1);

	/**
	 * Prints a message only to the viewport debug overlay (GEngine->AddOnScreenDebugMessage).
	 *
	 * @param Msg    The message string to display.
	 * @param Color  The color of the on-screen message.
	 * @param Key    The message key (-1 = always new line).
	 */
	void PrintToScreen(const FString& Msg,
	                   const FColor& Color = FColor::MakeRandomColor(),
	                   int32 Key = -1);

	/**
	 * Logs a message to the Output Log under the LogSuperManager category at Warning verbosity.
	 *
	 * @param Msg  The message string to log.
	 */
	void PrintToLog(const FString& Msg);

	/**
	 * Opens a blocking modal dialog with the given message.
	 *
	 * @param MsgType           The button configuration (Ok, YesNo, etc.).
	 * @param Msg               The message body to display.
	 * @param bShowMsgAsWarning If true, the dialog title is set to "Warning".
	 * @return                  The user's response (e.g. EAppReturnType::Yes).
	 */
	EAppReturnType::Type ShowMsgDialog(EAppMsgType::Type MsgType,
	                                   const FString& Msg,
	                                   bool bShowMsgAsWarning = true);

	/**
	 * Convenience wrapper: opens a modal Ok dialog titled "Warning".
	 *
	 * @param Msg  The message body.
	 */
	void ShowOkMsgDialog(const FString& Msg);

	/**
	 * Convenience wrapper: opens a Yes/No dialog and returns true if the user clicked Yes.
	 *
	 * @param Msg  The question to present.
	 * @return     True if the user confirmed with Yes.
	 */
	bool ShowYesNoMsgDialog(const FString& Msg);

	/**
	 * Displays a transient toast notification in the Unreal Editor's notification area.
	 * Non-blocking; fades out automatically.
	 *
	 * @param Msg  The notification text.
	 */
	void ShowNotifyInfo(const FString& Msg);

} // namespace SuperManagerUtils
