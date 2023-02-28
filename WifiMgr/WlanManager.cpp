#include "pch.h"
#include "CWifiMgr.h"
#include "WifiMgrDlg.h"
#include "WlanManager.h"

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

extern DWORD g_nRecoveryCount;
extern bool g_bWiFiRecoveryEnabled;

extern std::mutex g_mtxList;

static std::string	g_strConnectingSSID;
static WCHAR		g_wstrConnectingProfile[WLAN_MAX_NAME_LENGTH] = { 0 };
static CLOSE_REASON	g_iCloseReason = CLOSE_REASON::plugin_start;
static bool			g_bDoingRecovery = false;

WIFI_STATUS		g_wifiStatus = WIFI_STATUS::initial;

VOID UpdateWiFiListUI(CWifiMgrDlg* pThis, BOOL bUpdate);
void DumpReason(BOOL bIsRecovery, CLOSE_REASON iReason);
VOID WR_DoRecovery(CLOSE_REASON iReason);

void WlanManager::OnNotificationCallback(PVOID pNotifyData, PVOID pContext)
{
	static ULONGLONG ullTimeDisconnected = 0, ullTimeConnStart = 0, ullTimeConnEnd = 0;

	PWLAN_NOTIFICATION_DATA data = (PWLAN_NOTIFICATION_DATA)pNotifyData;
	if (data == NULL)
	{
		return;
	}

	DWORD NotificationSource = data->NotificationSource;
	DWORD NotificationCode = data->NotificationCode;

	CWifiMgrDlg* pThis = (CWifiMgrDlg*)pContext;
	PVOID pData = NULL;
	if ((data->pData != NULL) && (data->dwDataSize > 0))
	{
		pData = (PVOID)malloc(data->dwDataSize);
		if (pData)
		{
			memcpy(pData, data->pData, data->dwDataSize);
		}
	}
	std::thread t(&CWifiMgrDlg::Dump, pThis, NotificationSource, NotificationCode, pData);
	t.detach();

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
		}
		break;

		case wlan_notification_acm_disconnected:
		{
			WIFI_STATUS lastStatus = g_wifiStatus;

			ullTimeDisconnected = GetTickCount64();
			CWifiMgr::getInstance().m_bIsConnected = FALSE;
			g_wifiStatus = WIFI_STATUS::disconnected;

			if (CWifiMgr::getInstance().GetRadioState())
			{
				if (lastStatus == WIFI_STATUS::disconnecting)
				{
					//0	user disconnect or switch ap
					g_iCloseReason = CLOSE_REASON::user_close;
					DumpReason(FALSE, g_iCloseReason);
				}
				else
				{
					//1	auto disconnect(signal too weak or disappear)
					g_iCloseReason = CLOSE_REASON::auto_close;
					DumpReason(FALSE, g_iCloseReason);

					std::thread([] {	WR_DoRecovery(g_iCloseReason);	}).detach();
				}
			}
			else
			{
				//2	wifi off or flight mode on
				g_iCloseReason = CLOSE_REASON::radio_off;
				DumpReason(FALSE, g_iCloseReason);
			}
		}
		break;
		case wlan_notification_acm_connection_start:
		{
			ullTimeConnStart = GetTickCount64();
			g_wifiStatus = WIFI_STATUS::connecting;

			PWLAN_CONNECTION_NOTIFICATION_DATA pConnData = (PWLAN_CONNECTION_NOTIFICATION_DATA)data->pData;
			if (pConnData)
			{
				g_strConnectingSSID = std::string((char*)pConnData->dot11Ssid.ucSSID, pConnData->dot11Ssid.uSSIDLength);
				wcscpy_s(g_wstrConnectingProfile, pConnData->strProfileName);
			}
		}
		break;
		case wlan_notification_acm_connection_complete:
		{
			ullTimeConnEnd = GetTickCount64();
			g_strConnectingSSID = "";
			memset(g_wstrConnectingProfile, 0, sizeof(g_wstrConnectingProfile));

			PWLAN_CONNECTION_NOTIFICATION_DATA pConnData = (PWLAN_CONNECTION_NOTIFICATION_DATA)data->pData;

			if (pConnData)
			{
				CWifiMgr::getInstance().SetLastConnected(pConnData->dot11Ssid);

				WLAN_REASON_CODE codeReason = pConnData->wlanReasonCode;
				if (WLAN_REASON_CODE_SUCCESS == codeReason)
				{
					g_wifiStatus = WIFI_STATUS::connected;
					CWifiMgr::getInstance().m_bIsConnected = TRUE;

					if (g_bDoingRecovery)
					{
						DBG_INFO("recovery 1 cost: %ds", ullTimeConnEnd - ullTimeConnStart);
						DBG_INFO("recovery 2 cost: %ds", ullTimeConnEnd - ullTimeDisconnected);
						DBG_INFO("recovery-success!!!!");

						//recovery count increase
						g_nRecoveryCount++;
						g_bDoingRecovery = false;
					}

					g_iCloseReason = CLOSE_REASON::initial;
					//vecFailedWifi.clear();
					DumpReason(FALSE, g_iCloseReason);

					CWifiMgr::getInstance().UpdateCurrentWifiConnect(pConnData->dot11Ssid, pConnData->strProfileName);
				}
				else
				{
					g_wifiStatus = WIFI_STATUS::connected_fail;

					if (g_bDoingRecovery)
					{
						DBG_INFO("recovery-fail !!!!!");						
						g_bDoingRecovery = false;
					}
					g_iCloseReason = CLOSE_REASON::connect_fail;
					DumpReason(FALSE, g_iCloseReason);

					//connect to last wifi
					std::thread([] {	WR_DoRecovery(g_iCloseReason);	}).detach();
				}
			}

			std::thread([=] {	UpdateWiFiListUI(pThis, FALSE);	}).detach();
		}
		break;

		case wlan_notification_acm_scan_complete:    //available network enumeration may be incorrect
		{
		}
		break;
		case wlan_notification_acm_scan_list_refresh:
		{
			std::thread([=] {	
					UpdateWiFiListUI(pThis, TRUE);
					
					if (!CWifiMgr::getInstance().m_bIsConnected)
					{
						WR_DoRecovery(g_iCloseReason);
					}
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
			DumpReason(FALSE, g_iCloseReason);

			CWifiMgr::getInstance().SetRadioState(FALSE);
		}
		break;

		//case wlan_notification_acm_profile_change:
		//{
		//  //pConnData is NULL
		//	PWLAN_CONNECTION_NOTIFICATION_DATA pConnData = (PWLAN_CONNECTION_NOTIFICATION_DATA)data->pData;
		// 
		//	std::thread t(&CWifiMgrDlg::RefreshUI, pThis);
		//	t.detach();
		//}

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
			//Windows 10 22H2 会出现NotificationCode = 59
			DBG_INFO("WLAN_NOTIFICATION_SOURCE_MSM: %d", NotificationCode);
		}

		if (NotificationCode == wlan_notification_msm_radio_state_change)
		{
			PWLAN_PHY_RADIO_STATE pRadioState = (PWLAN_PHY_RADIO_STATE)data->pData;
			if (pRadioState && (pRadioState->dot11HardwareRadioState == dot11_radio_state_on) &&
				(pRadioState->dot11SoftwareRadioState == dot11_radio_state_on))
			{
				CWifiMgr::getInstance().SetRadioState(TRUE);
			}
			else
			{
				CWifiMgr::getInstance().SetRadioState(FALSE);
			}
		}
		else if (NotificationCode == wlan_notification_msm_signal_quality_change)
		{
			ULONG newQuality = *(ULONG*)(data->pData);

			DBG_INFO("event: wlan_notification_msm_signal_quality_change, new quality: %d", newQuality);

			if (pThis->m_bRefreshBySig)
			{
				CWifiMgr::getInstance().UpdateCurrentWifiQuality(newQuality);

				//if (g_wifiStatus != WIFI_STATUS::connecting)
				{
					std::thread([=] {	UpdateWiFiListUI(pThis, FALSE);	}).detach();
				}
			}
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

static void DumpReason(BOOL bIsRecovery, CLOSE_REASON iReason)
{
	std::thread([] {	CWifiMgrDlg::Dump3(FALSE, (int)g_iCloseReason);	}).detach();

	CHAR szBuf[1024] = { 0 };
	
	//0	user disconnect or switch ap
	//1	auto disconnect
	//2	wifi off or flight mode on
	//3	netcard disabled
	//4	init state or session unlock
	//5 connect fail, try next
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

static void UpdateWiFiListUI(CWifiMgrDlg* pThis, BOOL bUpdate)
{
	if (g_wifiStatus == WIFI_STATUS::connecting)
		return;

	if (bUpdate)
	{
		CWifiMgr::getInstance().UpdateAvailableWifi();
	}

	g_mtxList.lock();
	pThis->RefreshWifiList();
	g_mtxList.unlock();
}


VOID WR_DoRecovery(CLOSE_REASON iReason)
{
	if (!g_bWiFiRecoveryEnabled)
	{
		DBG_INFO("WiFi-recovery disabled, return");
		return;
	}

	if (CLOSE_REASON::initial == iReason)
	{
		DBG_INFO("initial state, no need to recovery");
		return;
	}

	if (CLOSE_REASON::user_close == iReason)
	{
		DBG_INFO("wifi is disconnected by user, no need to recovery");
		return;
	}

	//connecting or connected, quit
	if (g_wifiStatus == WIFI_STATUS::connecting || g_wifiStatus == WIFI_STATUS::connected)
	{
		DBG_INFO("wifi is connecting or connected, quit recovery");
		return;
	}

	////has auto-connect wifi, quit
	//if (CWifiMgr::getInstance().m_bHasAutoWifi)
	//{
	//	DBG_INFO("has auto connect wifi, quit recovery");
	//}

	//0.start recovery
	DBG_INFO("==== 0.start recovery");

	std::vector<WifiInfo> vecWifis = CWifiMgr::getInstance().GetAvailableWiFi();
	SIZE_T nCountHasProfile = 0;
	SIZE_T nIndex = 0;
	SIZE_T nLastIndexHasProfile = 0;

	for (const auto& info : vecWifis)
	{
		if (info.bHasProfile)
		{
			nLastIndexHasProfile = nIndex;
			nCountHasProfile++;
		}
		nIndex++;
	}
	DBG_INFO("==== 1.has %d availble ap", nCountHasProfile);

	if (nCountHasProfile == 0)
	{
		DBG_INFO("==== 2.no available ap found");
		return;
	}
	else if (nCountHasProfile == 1)
	{
		DBG_INFO("==== 2.only 1 available ap");
		if (!CWifiMgr::getInstance().ConnectByProfile(vecWifis[nLastIndexHasProfile], vecWifis[nLastIndexHasProfile].wlanNetwork.strProfileName))
		{
			g_bDoingRecovery = true;
			DBG_INFO("=====success====");
		}
		else
		{
			DBG_ERROR("=====fail====");
		}
		return;
	}

	if (iReason == CLOSE_REASON::auto_close || iReason == CLOSE_REASON::connect_fail)   //不连上次WiFi，连接信号最好的WiFi
	{
		if (CWifiMgr::getInstance().m_strLastConnSSID.length() != 0)
		{
			DBG_INFO("==== 3.connect to best ap, but not last: %ws",
				util_string::utf8string2wstring(CWifiMgr::getInstance().m_strLastConnSSID).c_str());
		}
		else
		{
			DBG_INFO("==== 3.connect to best ap, last ap not found");
		}

		for (const auto& info : vecWifis)
		{
			if (info.bHasProfile)
			{
				if (info.utf8ssid == CWifiMgr::getInstance().m_strLastConnSSID)
				{
					continue;
				}

				//if (info.iAutoConnect == 2)
				//{
				//	DBG_INFO("=====%s is a auto-ap ====", util_string::utf8string2wstring(info.utf8ssid).c_str());
				//	return;
				//}

				if (!CWifiMgr::getInstance().ConnectByProfile(info, info.wlanNetwork.strProfileName))
				{
					g_bDoingRecovery = true;
					DBG_INFO("=====success====");
					return;
				}
				else
				{
					DBG_INFO("=====fail====");
				}
			}
		}

		CWifiMgr::getInstance().m_strLastConnSSID = "";
	}
	//else if (iReason == 5)   //连接WiFi失败，换其他
	//{
	//	DBG_INFO("==== 4.connect to next ap");

	//	for (const auto& info : vecWifis)
	//	{
	//		if (info.bHasProfile)
	//		{
	//			bool bSkip = false;
	//			for (const auto& failedwifi : vecFailedWifi)
	//			{
	//				if (failedwifi.compare(info.szSSID) == 0)
	//				{
	//					bSkip = true;
	//					break;
	//				}
	//			}
	//			if (bSkip)
	//				continue;

	//			if (!CWifiMgr::getInstance().ConnectByProfile(info, info.wszProfileName))
	//			{
	//				DBG_INFO("=====success====");
	//				return;
	//			}
	//			else
	//			{
	//				DBG_INFO("=====fail====");
	//			}
	//		}
	//	}
	//}
	else  //先连接上次WiFi
	{
		if (CWifiMgr::getInstance().m_strLastConnSSID.length() != 0)
		{
			DBG_INFO("==== 4.connect to last ap: %ws",
				util_string::utf8string2wstring(CWifiMgr::getInstance().m_strLastConnSSID).c_str());

			for (const auto& info : vecWifis)
			{
				if (info.utf8ssid == CWifiMgr::getInstance().m_strLastConnSSID)
				{
					DBG_INFO("find last connect WiFi: %d", info.index);
					if (!CWifiMgr::getInstance().ConnectByProfile(info, info.wlanNetwork.strProfileName))
					{
						g_bDoingRecovery = true;
						DBG_INFO("=====success====");
						return;
					}
					else
					{
						DBG_INFO("=====fail====");
					}
					break;
				}
			}
		}

		DBG_INFO("==== 5.no last ap record or connect fail, change to best");

		for (const auto& info : vecWifis)
		{
			if (info.bHasProfile)
			{
				if (info.utf8ssid == CWifiMgr::getInstance().m_strLastConnSSID)
				{
					continue;
				}
				if (!CWifiMgr::getInstance().ConnectByProfile(info, info.wlanNetwork.strProfileName))
				{
					g_bDoingRecovery = true;
					DBG_INFO("=====success====");
					return;
				}
				else
				{
					DBG_INFO("=====fail====");
				}
			}
		}

	}

	g_bDoingRecovery = false;
	DBG_INFO("=====6.no available ap found or error happens====");
}
