#include "Utils/SuperManagerUtils.h"

#include "Framework/Notifications/NotificationManager.h"
#include "Misc/MessageDialog.h"
#include "Widgets/Notifications/SNotificationList.h"

// Define the custom log category declared in the header.
// All SuperManager systems must route their logs through LogSuperManager — never LogTemp.
DEFINE_LOG_CATEGORY(LogSuperManager);

namespace SuperManagerUtils
{

void Print(const FString& Msg, const FColor& Color, const int32 Key)
{
	// Route to both output channels so nothing is silently lost.
	PrintToScreen(Msg, Color, Key);
	PrintToLog(Msg);
}

void PrintToScreen(const FString& Msg, const FColor& Color, const int32 Key)
{
	// GEngine can be null in headless/commandlet contexts, so always guard.
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(Key, 6.0f, Color, Msg);
	}
}

void PrintToLog(const FString& Msg)
{
	// Log at Warning so the message is visible in a default filter.
	// Callers that need Error verbosity should use UE_LOG directly with LogSuperManager.
	UE_LOG(LogSuperManager, Warning, TEXT("%s"), *Msg);
}

EAppReturnType::Type ShowMsgDialog(const EAppMsgType::Type MsgType,
                                   const FString& Msg,
                                   const bool bShowMsgAsWarning)
{
	if (bShowMsgAsWarning)
	{
		const FText MsgTitle = FText::FromString(TEXT("Warning"));
		return FMessageDialog::Open(MsgType, FText::FromString(Msg), &MsgTitle);
	}

	return FMessageDialog::Open(MsgType, FText::FromString(Msg));
}

void ShowOkMsgDialog(const FString& Msg)
{
	ShowMsgDialog(EAppMsgType::Ok, Msg, /*bShowMsgAsWarning=*/true);
}

bool ShowYesNoMsgDialog(const FString& Msg)
{
	const EAppReturnType::Type Result = ShowMsgDialog(EAppMsgType::YesNo, Msg);
	return Result == EAppReturnType::Yes;
}

void ShowNotifyInfo(const FString& Msg)
{
	FNotificationInfo NotifyInfo(FText::FromString(Msg));
	NotifyInfo.bUseLargeFont  = true;
	NotifyInfo.FadeOutDuration = 7.0f;

	FSlateNotificationManager::Get().AddNotification(NotifyInfo);
}

} // namespace SuperManagerUtils
