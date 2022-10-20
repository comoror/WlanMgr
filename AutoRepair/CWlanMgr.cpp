#include <Windows.h>
#include <wlanapi.h>
#include "defines.h"
#include "CWlanMgr.h"

CWlanMgr::CWlanMgr()
{
	m_wlanHandle = NULL;

	LOG_TRACE("CWlanMgr");
}

DWORD CWlanMgr::RegisteCallback(WLAN_NOTIFICATION_CALLBACK callbackfunc, bool isRegister)
{
	if (isRegister)
	{
		if (!initialHandle())
		{
			return false;
		}
		DWORD dd;
		// 注册消息通知回调
		if ((dd = WlanRegisterNotification(m_wlanHandle,
			WLAN_NOTIFICATION_SOURCE_ALL, TRUE,
			WLAN_NOTIFICATION_CALLBACK(OnNotificationCallback),
			NULL, nullptr, nullptr)) != ERROR_SUCCESS)
		{
			LOG_TRACE(L"wlanRegisterNotification failed with error: ");
			// std::cout << "wlanRegisterNotification failed with error:" << std::endl;
			m_wlanHandle = NULL;
			return false;
		}
	}
	else
	{
		if (WlanRegisterNotification(m_wlanHandle,
			WLAN_NOTIFICATION_SOURCE_NONE, TRUE,
			NULL,
			NULL, nullptr, nullptr) != ERROR_SUCCESS)// dispose wlan callback
		{
			LOG_TRACE(L"dispose wlan notify change success.");
		}
	}
	return true;
}
