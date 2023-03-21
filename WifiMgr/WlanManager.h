#pragma once

enum class CLOSE_REASON
{
	initial,
	user_close,
	auto_close,
	radio_off,
	netcard_disable,
	plugin_start,
	session_unlock,
	connect_fail,
};

typedef struct _LogWlanEventData
{
	SYSTEMTIME ct;
	DWORD NotificationSource;
	DWORD NotificationCode;
	PVOID pData;

	_LogWlanEventData()
	{
		GetLocalTime(&ct);
	}

}LogWlanEventData;

typedef struct _LogReasonData
{
	SYSTEMTIME ct;
	CLOSE_REASON iReason;

	_LogReasonData()
	{
		GetLocalTime(&ct);
	}
}LogReasonData;

namespace WlanManager
{
	void OnNotificationCallback(PVOID pNotifyData, PVOID pContext);

	void StartWlanSvcDeamon();

	void LogStart();
	void LogStop();
}