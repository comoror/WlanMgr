#include "pch.h"
#include "CWifiMgr.h"
#include "WifiMgrDlg.h"
#include "CWmiHelper.h"
#include "WlanManager.h"
//#include "CTaskQueue.h"

const char* notifyInfoACM[] = {
	"wlan_notification_acm_start",
	"wlan_notification_acm_autoconf_enabled",
	"wlan_notification_acm_autoconf_disabled",
	"wlan_notification_acm_background_scan_enabled",
	"wlan_notification_acm_background_scan_disabled",
	"wlan_notification_acm_bss_type_change",
	"wlan_notification_acm_power_setting_change",
	"wlan_notification_acm_scan_complete",
	"wlan_notification_acm_scan_fail",
	"wlan_notification_acm_connection_start",
	"wlan_notification_acm_connection_complete",
	"wlan_notification_acm_connection_attempt_fail",
	"wlan_notification_acm_filter_list_change",
	"wlan_notification_acm_interface_arrival",
	"wlan_notification_acm_interface_removal",
	"wlan_notification_acm_profile_change",
	"wlan_notification_acm_profile_name_change",
	"wlan_notification_acm_profiles_exhausted",
	"wlan_notification_acm_network_not_available",
	"wlan_notification_acm_network_available",
	"wlan_notification_acm_disconnecting",
	"wlan_notification_acm_disconnected",
	"wlan_notification_acm_adhoc_network_state_change",
	"wlan_notification_acm_profile_unblocked",
	"wlan_notification_acm_screen_power_change",
	"wlan_notification_acm_profile_blocked",
	"wlan_notification_acm_scan_list_refresh",
	"wlan_notification_acm_operational_state_change",
	"wlan_notification_acm_end",
};

const char* notifyInfoMSM[] = {
	"wlan_notification_msm_start",
	"wlan_notification_msm_associating",
	"wlan_notification_msm_associated",
	"wlan_notification_msm_authenticating",
	"wlan_notification_msm_connected",
	"wlan_notification_msm_roaming_start",
	"wlan_notification_msm_roaming_end",
	"wlan_notification_msm_radio_state_change",
	"wlan_notification_msm_signal_quality_change",
	"wlan_notification_msm_disassociating",
	"wlan_notification_msm_disconnected",
	"wlan_notification_msm_peer_join",
	"wlan_notification_msm_peer_leave",
	"wlan_notification_msm_adapter_removal",
	"wlan_notification_msm_adapter_operation_mode_change ",
	"wlan_notification_msm_link_degraded",
	"wlan_notification_msm_link_improved",
	"wlan_notification_msm_end",
};

const char* notifyInfoONEX[] = {
	"wlan_notification_onex_start",
	"OneXNotificationTypeResultUpdate",
	"OneXNotificationTypeAuthRestarted",
	"OneXNotificationTypeEventInvalid",
	"wlan_notification_onex_end",
};

static const char* notifyInfoAuth[] = {
	"INVALID",
	"80211_OPEN", //1,
	"80211_SHARED_KEY", //2,
	"WPA", //3,
	"WPA_PSK", //4,
	"WPA_NONE", //5,               // used in NatSTA only
	"RSNA", //6,
	"RSNA_PSK", //7,
	"WPA3", //8,               // means WPA3 Enterprise 192 bits
	"WPA3_SAE", //9,
#if (NTDDI_VERSION >= NTDDI_WIN10_VB)
	"OWE", //10,
#endif
#if (NTDDI_VERSION >= NTDDI_WIN10_FE)
	"WPA3_ENT", //11,
#endif
};


static CLOSE_REASON	g_iCloseReason = CLOSE_REASON::plugin_start;
//static CTaskQueue	g_qLogTask;
bool			g_bEnableUpdateConnectivity = true;
WIFI_STATUS		g_wifiStatus = WIFI_STATUS::initial;

static VOID		RefreshUIAsync(CWifiMgrDlg* pThis);
static VOID		RefreshUIAsync2(CWifiMgrDlg* pThis, LogWlanEventData* data1, LogReasonData* data2);
static VOID		DumpReason(CLOSE_REASON iReason);

int threadWlanSvcDeamon();
//void LogWlanEvent(void* pParam);
//void LogCloseReason(void* pParam);

void WlanManager::OnNotificationCallback(PVOID pNotifyData, PVOID pContext)
{
	static ULONGLONG ullTimeDisconnected = 0, ullTimeConnStart = 0, ullTimeConnEnd = 0;

	PWLAN_NOTIFICATION_DATA data = (PWLAN_NOTIFICATION_DATA)pNotifyData;
	if (data == NULL)
	{
		return;
	}

	if (CWifiMgr::getInstance().m_guidCurrentInf != GUID_NULL &&
		data->InterfaceGuid != CWifiMgr::getInstance().m_guidCurrentInf)
	{
		DBG_INFO("not current interface, current:%hs, notify:%hs", 
			util_string::guid_to_string(CWifiMgr::getInstance().m_guidCurrentInf).c_str(),
			util_string::guid_to_string(data->InterfaceGuid).c_str());
		return;
	}
	
	DWORD NotificationSource = data->NotificationSource;
	DWORD NotificationCode = data->NotificationCode;
	CWifiMgrDlg* pThis = (CWifiMgrDlg*)pContext;

	LogWlanEventData* pEventData = new LogWlanEventData;
	//pEventData->pThis = pThis;
	pEventData->NotificationSource = NotificationSource;
	pEventData->NotificationCode = NotificationCode;
	if ((data->pData != NULL) && (data->dwDataSize > 0))
	{
		pEventData->pData = malloc(data->dwDataSize);
		if (pEventData->pData)
		{
			memset(pEventData->pData, 0, data->dwDataSize);
			memcpy(pEventData->pData, data->pData, data->dwDataSize);
		}
	}
	else
	{
		pEventData->pData = NULL;
	}
	//g_qLogTask.push(CTaskQueue::TaskElement(&LogWlanEvent, pEventData));
	RefreshUIAsync2(pThis, pEventData, NULL);

	if (NotificationSource == WLAN_NOTIFICATION_SOURCE_ACM)
	{
		if (NotificationCode <= wlan_notification_acm_end)
		{
			DBG_INFO("WLAN_NOTIFICATION_SOURCE_ACM: %hs", notifyInfoACM[NotificationCode]);
		}
		else
		{
			DBG_INFO("WLAN_NOTIFICATION_SOURCE_ACM: %d", NotificationCode);
		}

		switch (NotificationCode)
		{
		case wlan_notification_acm_disconnecting:
		{
			g_wifiStatus = WIFI_STATUS::disconnecting;
			CWifiMgr::getInstance().m_bIsConnected = FALSE;
		}
		break;

		case wlan_notification_acm_disconnected:
		{
			WIFI_STATUS lastStatus = g_wifiStatus;
			ullTimeDisconnected = GetTickCount64();

			g_wifiStatus = WIFI_STATUS::disconnected;
			CWifiMgr::getInstance().m_bIsConnected = FALSE;			
			CWifiMgr::getInstance().UpdateCurrentWifiDisConnect();
			RefreshUIAsync(pThis);

			if (CWifiMgr::getInstance().GetRadioState())
			{
				if (lastStatus == WIFI_STATUS::disconnecting)
				{
					//0	user disconnect or switch ap
					g_iCloseReason = CLOSE_REASON::user_close;
				}
				else
				{
					//1	auto disconnect(signal too weak or disappear)
					g_iCloseReason = CLOSE_REASON::auto_close;
				}
			}
			else
			{
				//2	wifi off or flight mode on
				g_iCloseReason = CLOSE_REASON::radio_off;
			}

			LogReasonData* pReasonData = new LogReasonData;
			pReasonData->iReason = g_iCloseReason;
			//g_qLogTask.push(CTaskQueue::TaskElement(&LogCloseReason, pReasonData));
			RefreshUIAsync2(pThis, NULL, pReasonData);
		}
		break;
		case wlan_notification_acm_connection_start:
		{
			ullTimeConnStart = GetTickCount64();
			g_wifiStatus = WIFI_STATUS::connecting;
		}
		break;
		case wlan_notification_acm_connection_complete:
		{
			ullTimeConnEnd = GetTickCount64();
			PWLAN_CONNECTION_NOTIFICATION_DATA pConnData = (PWLAN_CONNECTION_NOTIFICATION_DATA)data->pData;

			if (pConnData)
			{
				CWifiMgr::getInstance().SetLastConnected(pConnData->dot11Ssid);

				WLAN_REASON_CODE codeReason = pConnData->wlanReasonCode;
				if (WLAN_REASON_CODE_SUCCESS == codeReason)
				{
					g_wifiStatus = WIFI_STATUS::connected;
					CWifiMgr::getInstance().m_bIsConnected = TRUE;
					CWifiMgr::getInstance().UpdateCurrentWifiConnect(pConnData->dot11Ssid, pConnData->strProfileName);

					DBG_INFO("recovery 1 cost: %dms", ullTimeConnEnd - ullTimeConnStart);
					DBG_INFO("recovery 2 cost: %dms", ullTimeConnEnd - ullTimeDisconnected);

					g_iCloseReason = CLOSE_REASON::initial;
				}
				else
				{
					g_wifiStatus = WIFI_STATUS::connected_fail;
					CWifiMgr::getInstance().m_bIsConnected = FALSE;
					CWifiMgr::getInstance().UpdateCurrentWifiDisConnect();

					g_iCloseReason = CLOSE_REASON::connect_fail;
				}

				LogReasonData* pReasonData = new LogReasonData;
				pReasonData->iReason = g_iCloseReason;
				//g_qLogTask.push(CTaskQueue::TaskElement(&LogCloseReason, pReasonData));
				RefreshUIAsync2(pThis, NULL, pReasonData);

				std::thread([] {
					g_bEnableUpdateConnectivity = false;
					Sleep(1000);
					CWifiMgr::getInstance().UpdateConnectivity();
					g_bEnableUpdateConnectivity = true;
					}).detach();

			}

			RefreshUIAsync(pThis);
		}
		break;

		case wlan_notification_acm_scan_complete:    //available network enumeration may be incorrect
		{
			CWifiMgr::getInstance().SetRadioState(TRUE);
		}
		break;
		case wlan_notification_acm_scan_list_refresh:
		{
			std::thread([=] {	
				CWifiMgr::getInstance().UpdateAvailableWifi();
				RefreshUIAsync(pThis);
			}).detach();
		}
		break;

		//The wlan_notification_acm_network_available notification is sent when all of the following conditions occur :
		//	 - The wireless service finds connectable networks after a scan
		//	 - The interface is in the disconnected state;
		//	 - There is no compatible auto - connect profile that the wireless service can use to connect.
		//case wlan_notification_acm_network_available:
		//case wlan_notification_acm_interface_arrival:
		//{
		//	if (g_bWiFiRecoveryEnabled)
		//	{
		//		//scan immediately
		//		std::thread([] {	CWifiMgr::getInstance().Rescan();	}).detach();
		//	}
		//}
		//break;

		case wlan_notification_acm_interface_removal:
		{
			//3 netcard disabled or unplug
			g_iCloseReason = CLOSE_REASON::netcard_disable;

			LogReasonData* pReasonData = new LogReasonData;
			pReasonData->iReason = g_iCloseReason;
			//g_qLogTask.push(CTaskQueue::TaskElement(&LogCloseReason, pReasonData));
			RefreshUIAsync2(pThis, NULL, pReasonData);

			CWifiMgr::getInstance().SetRadioState(FALSE);
			CWifiMgr::getInstance().m_bIsConnected = FALSE;
			CWifiMgr::getInstance().UpdateCurrentWifiDisConnect();
			CWifiMgr::getInstance().m_guidCurrentInf = GUID_NULL;

			RefreshUIAsync(pThis);

			//Update available netcard
			std::thread([] {	CWifiMgr::getInstance().Rescan();	}).detach();
		}
		break;

		default:
			break;
		}
	}
	else if (NotificationSource == WLAN_NOTIFICATION_SOURCE_MSM)
	{
	if (NotificationCode <= wlan_notification_msm_end)
	{
		DBG_INFO("WLAN_NOTIFICATION_SOURCE_MSM: %hs", notifyInfoMSM[NotificationCode]);
	}
	else
	{
		//Windows 10 22H2 »á³öÏÖNotificationCode = 59
		DBG_INFO("WLAN_NOTIFICATION_SOURCE_MSM: %d", NotificationCode);
	}

	if (NotificationCode == wlan_notification_msm_radio_state_change)
		{
			PWLAN_PHY_RADIO_STATE pRadioState = (PWLAN_PHY_RADIO_STATE)data->pData;

			if (pRadioState)
			{
				bool bHardwareRadioState = (pRadioState->dot11HardwareRadioState == dot11_radio_state_on);
				bool bSoftwareRadioState = (pRadioState->dot11SoftwareRadioState == dot11_radio_state_on);

				DBG_INFO("event: wlan_notification_msm_radio_state_change, hardware: %hs, software: %hs",
					bHardwareRadioState ? "on" : "off",
					bSoftwareRadioState ? "on" : "off");

				if (bHardwareRadioState && bSoftwareRadioState)
				{
					CWifiMgr::getInstance().SetRadioState(TRUE);
				}
				else
				{
					CWifiMgr::getInstance().SetRadioState(FALSE);
					CWifiMgr::getInstance().m_bIsConnected = FALSE;
					CWifiMgr::getInstance().UpdateCurrentWifiDisConnect();
					RefreshUIAsync(pThis);
				}
			}
		}
		else if (NotificationCode == wlan_notification_msm_signal_quality_change)
		{
			//if (CWifiMgr::getInstance().m_bIsConnected)
			//{
			//	ULONG newQuality = *(ULONG*)(data->pData);

			//	DBG_INFO("event: wlan_notification_msm_signal_quality_change, new quality: %d", newQuality);

			//	if (pThis->m_bRefreshBySig)
			//	{
			//		CWifiMgr::getInstance().UpdateCurrentWifiQuality(newQuality);

			//		RefreshUIAsync(pThis);
			//	}
			//}
		}
	}
	else if (NotificationSource == WLAN_NOTIFICATION_SOURCE_ONEX)
	{
		if ((NotificationCode <= 3) && (NotificationCode >= 1))
		{
			DBG_INFO("WLAN_NOTIFICATION_SOURCE_ONEX: %hs", notifyInfoONEX[NotificationCode]);
		}
		else
		{
			DBG_INFO("WLAN_NOTIFICATION_SOURCE_ONEX: %d", NotificationCode);
		}
	}
	else
	{
		DBG_INFO("source: 0x%08X", NotificationSource);
	}
}

void WlanManager::StartWlanSvcDeamon()
{
	std::thread t(threadWlanSvcDeamon);
	t.detach();
}

void WlanManager::LogStart()
{
	//std::thread([=] {	g_qLogTask.run();	}).detach();
}

void WlanManager::LogStop()
{
	//g_qLogTask.stop();
}

//void LogWlanEvent(void* pParam)
//{
//	LogWlanEventData* pEventData = (LogWlanEventData*)pParam;
//	if (pEventData == NULL)
//	{
//		return;
//	}
//	
//	CWifiMgrDlg::Dump((CWifiMgrDlg*)pEventData->pThis, pEventData->ct, pEventData->NotificationSource, pEventData->NotificationCode, pEventData->pData);
//
//	if (pEventData->pData)
//	{
//		free(pEventData->pData);
//		pEventData->pData = NULL;
//	}
//	free(pEventData);
//	pEventData = NULL;
//}
//
//void LogCloseReason(void* pParam)
//{
//	LogReasonData* pReasonData = (LogReasonData*)pParam;
//	if (pReasonData == NULL)
//	{
//		return;
//	}
//
//	DumpReason(pReasonData->iReason);
//	CWifiMgrDlg::Dump3(FALSE, pReasonData->ct, (int)pReasonData->iReason);
//
//	free(pReasonData);
//	pReasonData = NULL;
//}

static VOID DumpReason(CLOSE_REASON iReason)
{
	CHAR szBuf[1024] = { 0 };

	switch (iReason)
	{
	case CLOSE_REASON::initial:			strcat_s(szBuf, "reset reason");		break;
	case CLOSE_REASON::user_close:		strcat_s(szBuf, "user disconnect or switch ap");		break;
	case CLOSE_REASON::auto_close:		strcat_s(szBuf, "auto disconnect(wifi lost)");		break;
	case CLOSE_REASON::radio_off:		strcat_s(szBuf, "wifi off or flight mode on");		break;
	case CLOSE_REASON::netcard_disable:	strcat_s(szBuf, "netcard disabled or unplug");		break;
	case CLOSE_REASON::session_unlock:	strcat_s(szBuf, "session unlock");		break;
	case CLOSE_REASON::plugin_start:	strcat_s(szBuf, "plugin start");		break;
	case CLOSE_REASON::connect_fail:	strcat_s(szBuf, "connect fail, try last");		break;
	default:	strcat_s(szBuf, "unknown error");					break;
	}

	DBG_INFO("%hs", szBuf);
}

static VOID	RefreshUIAsync(CWifiMgrDlg* pThis)
{
	::PostMessage(pThis->m_hWnd, WM_WIFILIST_CHANGE, 0, 0);
}

static VOID	RefreshUIAsync2(CWifiMgrDlg* pThis, LogWlanEventData* data1, LogReasonData* data2)
{
	::PostMessage(pThis->m_hWnd, WM_LOGLIST_CHANGE, (WPARAM)data1, (LPARAM)data2);
}

int threadWlanSvcDeamon()
{
	while (true)
	{
		CWmiHelper wmi(L"root\\cimv2");
		DWORD dwWlanSvcPid = wmi.GetSvcPid(L"wlansvc", TRUE);
		DBG_INFO("WlanSvc pid: %d", dwWlanSvcPid);

		HANDLE hHandle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, dwWlanSvcPid);
		if (hHandle == NULL)
		{
			DBG_ERROR("OpenProcess fail: %d", GetLastError());
			break;
		}

		Sleep(10000);
	}
	return 0;
}