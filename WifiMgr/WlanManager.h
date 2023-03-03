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

namespace WlanManager
{
	void OnNotificationCallback(PVOID pNotifyData, PVOID pContext);

	void LogStart();
	void LogStop();
}