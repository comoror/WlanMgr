#include <Windows.h>
#include <wlanapi.h>
#include <thread>
#include "Log.h"
#include "WlanNotify.h"

#pragma comment(lib, "Wlanapi.lib")

const char* notifyInfoACM[] = {
	"wlan_notification_acm_start						 ",
	"wlan_notification_acm_autoconf_enabled				 ",
	"wlan_notification_acm_autoconf_disabled			 ",
	"wlan_notification_acm_background_scan_enabled		 ",
	"wlan_notification_acm_background_scan_disabled		 ",
	"wlan_notification_acm_bss_type_change				 ",
	"wlan_notification_acm_power_setting_change			 ",
	"wlan_notification_acm_scan_complete				 ",
	"wlan_notification_acm_scan_fail					 ",
	"wlan_notification_acm_connection_start				 ",
	"wlan_notification_acm_connection_complete			 ",
	"wlan_notification_acm_connection_attempt_fail		 ",
	"wlan_notification_acm_filter_list_change			 ",
	"wlan_notification_acm_interface_arrival			 ",
	"wlan_notification_acm_interface_removal			 ",
	"wlan_notification_acm_profile_change				 ",
	"wlan_notification_acm_profile_name_change			 ",
	"wlan_notification_acm_profiles_exhausted			 ",
	"wlan_notification_acm_network_not_available		 ",
	"wlan_notification_acm_network_available			 ",
	"wlan_notification_acm_disconnecting				 ",
	"wlan_notification_acm_disconnected					 ",
	"wlan_notification_acm_adhoc_network_state_change	 ",
	"wlan_notification_acm_profile_unblocked			 ",
	"wlan_notification_acm_screen_power_change			 ",
	"wlan_notification_acm_profile_blocked				 ",
	"wlan_notification_acm_scan_list_refresh			 ",
	"wlan_notification_acm_operational_state_change		 ",
	"wlan_notification_acm_end							 ",
};

const char* notifyInfoMSM[] = {
	"wlan_notification_msm_start						 ",
	"wlan_notification_msm_associating					 ",
	"wlan_notification_msm_associated					 ",
	"wlan_notification_msm_authenticating				 ",
	"wlan_notification_msm_connected					 ",
	"wlan_notification_msm_roaming_start				 ",
	"wlan_notification_msm_roaming_end					 ",
	"wlan_notification_msm_radio_state_change			 ",
	"wlan_notification_msm_signal_quality_change		 ",
	"wlan_notification_msm_disassociating				 ",
	"wlan_notification_msm_disconnected					 ",
	"wlan_notification_msm_peer_join					 ",
	"wlan_notification_msm_peer_leave					 ",
	"wlan_notification_msm_adapter_removal				 ",
	"wlan_notification_msm_adapter_operation_mode_change ",
	"wlan_notification_msm_link_degraded				 ",
	"wlan_notification_msm_link_improved				 ",
	"wlan_notification_msm_end							 ",
};

const char* notifyInfoONEX[] = {
	"wlan_notification_onex_start						 ",
	"OneXNotificationTypeResultUpdate					 ",
	"OneXNotificationTypeAuthRestarted					 ",
	"OneXNotificationTypeEventInvalid				 ",
	"wlan_notification_onex_end					 ",
};

VOID DumpLog(DWORD dwSource, DWORD dwCode, PVOID pData);

void WlanNotify::OnNotificationCallback(PVOID pNotifyData, PVOID pContext)
{
	PWLAN_NOTIFICATION_DATA data = (PWLAN_NOTIFICATION_DATA)pNotifyData;
	if (data == NULL)
	{
		return;
	}

	DWORD NotificationSource = data->NotificationSource;
	DWORD NotificationCode = data->NotificationCode;

	PVOID pData = NULL;
	if ((data->pData != NULL) && (data->dwDataSize > 0))
	{
		pData = (PVOID)malloc(data->dwDataSize);
		if (pData)
		{
			memcpy(pData, data->pData, data->dwDataSize);
		}
	}

	std::thread([=]() {
		DumpLog(NotificationSource, NotificationCode, pData);
		}).detach();
}

VOID DumpLog(DWORD dwSource, DWORD dwCode, PVOID pData)
{
	if (dwSource == WLAN_NOTIFICATION_SOURCE_ACM)
	{
		if (dwCode <= wlan_notification_acm_end)
		{
			LOG(MYEVENT_WLAN, "%hs", notifyInfoACM[dwCode]);
		}
		else
		{
			LOG(MYEVENT_WLAN, "WLAN_NOTIFICATION_SOURCE_ACM: %d", dwCode);
		}
	}
	else if (dwSource == WLAN_NOTIFICATION_SOURCE_MSM)
	{
		if (dwCode <= wlan_notification_msm_end)
		{
			LOG(MYEVENT_WLAN, "%hs", notifyInfoMSM[dwCode]);
		}
		else
		{
			//Windows 10 22H2 会出现NotificationCode = 59
			LOG(MYEVENT_WLAN, "WLAN_NOTIFICATION_SOURCE_MSM: %d", dwCode);
		}
	}
	else if (dwSource == WLAN_NOTIFICATION_SOURCE_ONEX)
	{
		if ((dwCode <= 3) && (dwCode >= 1))
		{
			LOG(MYEVENT_WLAN, "%hs", notifyInfoONEX[dwCode]);
		}
		else
		{
			LOG(MYEVENT_WLAN, "WLAN_NOTIFICATION_SOURCE_ONEX: %d", dwCode);
		}
	}
	else
	{
		LOG(MYEVENT_WLAN, "source: 0x%08X", dwCode);
	}

	if (pData)
	{
		free(pData);
		pData = NULL;
	}
}

DWORD WlanNotify::RegisteCallback(bool isRegister, PVOID pContext)
{
	HANDLE m_wlanHandle = NULL;

	DWORD dwRes = 0;
	DWORD dwClientVersion = 2;   //2：Client version for Windows Vista and Windows Server 2008
	DWORD dwCurVersion = 0;
	if ((dwRes = WlanOpenHandle(dwClientVersion, NULL, &dwCurVersion, &m_wlanHandle)) != ERROR_SUCCESS)
	{
		printf("WlanOpenHandle() fail: %d", dwRes);

		return -1;
	}

	if (isRegister)
	{
		// 注册消息通知回调
		if ((dwRes = WlanRegisterNotification(m_wlanHandle,
			WLAN_NOTIFICATION_SOURCE_ALL, TRUE,
			WLAN_NOTIFICATION_CALLBACK(OnNotificationCallback),
			pContext, nullptr, nullptr)) != ERROR_SUCCESS)
		{
			printf("WlanRegisterNotification() register fail %d", dwRes);
		}
	}
	else
	{
		if ((dwRes = WlanRegisterNotification(m_wlanHandle,
			WLAN_NOTIFICATION_SOURCE_NONE, TRUE,
			NULL,
			NULL, nullptr, nullptr)) != ERROR_SUCCESS)// dispose wlan callback
		{
			printf("WlanRegisterNotification() unregister fail %d.", dwRes);
		}
	}
	return dwRes;
}