//To-do: Wifi Recovery check
// AutoRepair.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include <Windows.h>
#include <wlanapi.h>
#include <conio.h>

#include "defines.h"
#include "CWifiMgr.h"

static const char* notifyInfoACM[] = {
	"wlan_notification_acm_start,						 ",
	"wlan_notification_acm_autoconf_enabled,			 ",
	"wlan_notification_acm_autoconf_disabled,			 ",
	"wlan_notification_acm_background_scan_enabled,		 ",
	"wlan_notification_acm_background_scan_disabled,	 ",
	"wlan_notification_acm_bss_type_change,				 ",
	"wlan_notification_acm_power_setting_change,		 ",
	"wlan_notification_acm_scan_complete,				 ",
	"wlan_notification_acm_scan_fail,					 ",
	"wlan_notification_acm_connection_start,			 ",
	"wlan_notification_acm_connection_complete,			 ",
	"wlan_notification_acm_connection_attempt_fail,		 ",
	"wlan_notification_acm_filter_list_change,			 ",
	"wlan_notification_acm_interface_arrival,			 ",
	"wlan_notification_acm_interface_removal,			 ",
	"wlan_notification_acm_profile_change,				 ",
	"wlan_notification_acm_profile_name_change,			 ",
	"wlan_notification_acm_profiles_exhausted,			 ",
	"wlan_notification_acm_network_not_available,		 ",
	"wlan_notification_acm_network_available,			 ",
	"wlan_notification_acm_disconnecting,				 ",
	"wlan_notification_acm_disconnected,				 ",
	"wlan_notification_acm_adhoc_network_state_change,	 ",
	"wlan_notification_acm_profile_unblocked,			 ",
	"wlan_notification_acm_screen_power_change,			 ",
	"wlan_notification_acm_profile_blocked,				 ",
	"wlan_notification_acm_scan_list_refresh,			 ",
	"wlan_notification_acm_operational_state_change,	 ",
	"wlan_notification_acm_end							 ",
};

static const char* notifyInfoMSM[] = {
	"wlan_notification_msm_start,						 ",
	"wlan_notification_msm_associating,					 ",
	"wlan_notification_msm_associated,					 ",
	"wlan_notification_msm_authenticating,				 ",
	"wlan_notification_msm_connected,					 ",
	"wlan_notification_msm_roaming_start,				 ",
	"wlan_notification_msm_roaming_end,					 ",
	"wlan_notification_msm_radio_state_change,			 ",
	"wlan_notification_msm_signal_quality_change,		 ",
	"wlan_notification_msm_disassociating,				 ",
	"wlan_notification_msm_disconnected,				 ",
	"wlan_notification_msm_peer_join,					 ",
	"wlan_notification_msm_peer_leave,					 ",
	"wlan_notification_msm_adapter_removal,				 ",
	"wlan_notification_msm_adapter_operation_mode_change,",
	"wlan_notification_msm_link_degraded,				 ",
	"wlan_notification_msm_link_improved,				 ",
	"wlan_notification_msm_end							 ",

};

void OnNotificationCallback(PWLAN_NOTIFICATION_DATA data, PVOID context)
{
	static bool s_bDisconnecting = false;
	static bool s_bRadioState = false;
	static int  s_iCloseReason = 0;   //0  不需要重连    1  Wifi自动断开	  2  Wifi开关恢复

	if (data == NULL)
	{
		return;
	}

	SYSTEMTIME ct;
	GetLocalTime(&ct);

	DWORD ncode = data->NotificationCode;
	if (data->NotificationSource == WLAN_NOTIFICATION_SOURCE_ACM)
	{
		if (ncode <= wlan_notification_acm_end)
		{
			LOG_TRACE("[%02d:%02d:%02d.%03d]WLAN_NOTIFICATION_SOURCE_ACM: %s", ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds,
				notifyInfoACM[ncode]);
		}
		else
		{
			LOG_TRACE("[%02d:%02d:%02d.%03d]WLAN_NOTIFICATION_SOURCE_ACM: %d", ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds,
				ncode);
		}

		switch (ncode)
		{
		case wlan_notification_acm_disconnecting:
		{
			s_bDisconnecting = true;
		}
			break;
		case wlan_notification_acm_disconnected:
		{
			PWLAN_CONNECTION_NOTIFICATION_DATA pConnData = (PWLAN_CONNECTION_NOTIFICATION_DATA)data->pData;
			CWifiMgr::getInstance().SetLastDisConnected(pConnData->dot11Ssid);

			char szSSID[DOT11_SSID_MAX_LENGTH] = { 0 };
			memset(szSSID, 0, DOT11_SSID_MAX_LENGTH);
			memcpy(szSSID, pConnData->dot11Ssid.ucSSID, pConnData->dot11Ssid.uSSIDLength);

			LOG_TRACE("[%02d:%02d:%02d.%03d] %s", ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds, szSSID);

			if (CWifiMgr::getInstance().GetRadioState())
			{
				if (s_bDisconnecting)
				{
					//1、用户切换Wifi或手动断开Wifi
					LOG_TRACE("--------手动切换Wifi或手动断开Wifi-----------");
					s_iCloseReason = 0;
				}
				else
				{
					//2、Wifi自动断开（原Wifi信号消失）
					LOG_TRACE("--------自动断开Wifi-----------");
					CWifiMgr::getInstance().Rescan();
					s_iCloseReason = 1;
				}
			}
			else
			{
				LOG_TRACE("--------用户关闭了无线或打开了飞行模式-----------");
				s_iCloseReason = 2;
			}

			s_bDisconnecting = false;
		}
			break;
		case wlan_notification_acm_connection_complete:
		{
			PWLAN_CONNECTION_NOTIFICATION_DATA pConnData = (PWLAN_CONNECTION_NOTIFICATION_DATA)data->pData;
			if (pConnData->wlanReasonCode != WLAN_REASON_CODE_SUCCESS) 
			{
				printf("wlanReasonCode %d\n", pConnData->wlanReasonCode);

				CWifiMgr::getInstance().Rescan();    //连接失败，重新扫描，重新连接
				s_iCloseReason = 1;
			}
			CWifiMgr::getInstance().SetLastConnected(pConnData->dot11Ssid);
		}
			break;

		case wlan_notification_acm_connection_attempt_fail:
		{
			PWLAN_CONNECTION_NOTIFICATION_DATA pConnData = (PWLAN_CONNECTION_NOTIFICATION_DATA)data->pData;
			printf("wlanReasonCode %d\n", pConnData->wlanReasonCode);

		}
			break;
		case wlan_notification_acm_profile_change:
		{
			//CWifiMgr::getInstance().UpdateWifiProfiles();
		}
		case wlan_notification_acm_scan_fail:
		{
			//CWifiMgr::getInstance().Rescan();
		}
			break;
		case wlan_notification_acm_scan_complete:
		{
			/**
			 * 1、所有的重连均在rescan完毕后进行，
			 * 2、正常的scan，会在Reconnect内部判断
			 * 3、断线重连开关的控制，可以在Reconnect内部判断
			*/
			if (s_iCloseReason)
			{
				CWifiMgr::getInstance().RefreshAvailableWifi();
				if (s_iCloseReason == 1)
					CWifiMgr::getInstance().Reconnect(false);
				else
					CWifiMgr::getInstance().Reconnect(true);

				s_iCloseReason = 0;
			}
		}
			break;
		default:
			break;
		}
	}
	else if (data->NotificationSource == WLAN_NOTIFICATION_SOURCE_MSM)
	{
		DWORD ncode = data->NotificationCode;
		if (ncode <= wlan_notification_msm_end)
		{
			LOG_TRACE("[%02d:%02d:%02d.%03d]WLAN_NOTIFICATION_SOURCE_MSM: %s", ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds,
				notifyInfoMSM[ncode]);
		}
		else
		{
			//Windows 10 22H2 会出现ncode = 59
			LOG_TRACE("[%02d:%02d:%02d.%03d]WLAN_NOTIFICATION_SOURCE_MSM: %d", ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds,
				ncode);
		}

		switch (ncode)
		{
		case wlan_notification_msm_radio_state_change:
		{
			PWLAN_PHY_RADIO_STATE pRadioState = (PWLAN_PHY_RADIO_STATE)data->pData;

			if ((pRadioState->dot11HardwareRadioState == dot11_radio_state_on) &&
				(pRadioState->dot11SoftwareRadioState == dot11_radio_state_on))
			{
				if (s_bRadioState)
					break;

				s_bRadioState = true;

				LOG_TRACE("====recover from Radio Off=====");
				CWifiMgr::getInstance().SetRadioState(true);
				CWifiMgr::getInstance().Rescan();
				s_iCloseReason = 2;
			}
			else if ((pRadioState->dot11HardwareRadioState == dot11_radio_state_off) ||
					 (pRadioState->dot11SoftwareRadioState == dot11_radio_state_off))
			{
				s_bRadioState = false;
				CWifiMgr::getInstance().SetRadioState(false);
			}
		}
			break;
		case wlan_notification_msm_connected:
		{
			//
		}
			break;
		case wlan_notification_msm_roaming_start: 
		{
			//no need for reconnect or rescan, will waste more time for reconnecting
		}
			break;
		default:
			break;
		}
	}
	else
	{
		LOG_TRACE("source: 0x%08X", data->NotificationSource);
	}
}

int main()
{
	LOG_TRACE("enter\n");
	setlocale(LC_ALL, "");

	DWORD failReason = 327685;
	WCHAR bufReason[MAX_PATH] = { 0 };
	if (ERROR_SUCCESS == WlanReasonCodeToString(failReason, MAX_PATH, bufReason, NULL))
	{
		printf("connect fail(%d): %ws", failReason, bufReason);
		//PluginIPC::SendAPConnectResultToUI(codeReason, util_string::wstring2utf8string(bufReason));
	}
	printf("WLAN_REASON_CODE_NETWORK_NOT_AVAILABLE %d\n", WLAN_REASON_CODE_NETWORK_NOT_AVAILABLE);
	printf("WLAN_REASON_CODE_NO_VISIBLE_AP %d\n", WLAN_REASON_CODE_NO_VISIBLE_AP);
	return 0;

	printf("WLAN_REASON_CODE_BASE %d\n\n", WLAN_REASON_CODE_BASE);			

	printf("WLAN_REASON_CODE_AC_BASE %d\n", WLAN_REASON_CODE_AC_BASE);			
	printf("WLAN_REASON_CODE_AC_CONNECT_BASE %d\n", WLAN_REASON_CODE_AC_CONNECT_BASE);			
	printf("WLAN_REASON_CODE_AC_END %d\n\n", WLAN_REASON_CODE_AC_END);			

	printf("WLAN_REASON_CODE_PROFILE_BASE %d\n", WLAN_REASON_CODE_PROFILE_BASE);			
	printf("WLAN_REASON_CODE_PROFILE_CONNECT_BASE %d\n", WLAN_REASON_CODE_PROFILE_CONNECT_BASE);			
	printf("WLAN_REASON_CODE_PROFILE_END %d\n\n", WLAN_REASON_CODE_PROFILE_END);			

	printf("WLAN_REASON_CODE_MSM_BASE %d\n", WLAN_REASON_CODE_MSM_BASE);			
	printf("WLAN_REASON_CODE_MSM_CONNECT_BASE %d\n", WLAN_REASON_CODE_MSM_CONNECT_BASE);			
	printf("WLAN_REASON_CODE_MSM_END %d\n\n", WLAN_REASON_CODE_MSM_END);			

	printf("WLAN_REASON_CODE_MSMSEC_BASE %d\n", WLAN_REASON_CODE_MSMSEC_BASE);			
	printf("WLAN_REASON_CODE_MSMSEC_CONNECT_BASE %d\n", WLAN_REASON_CODE_MSMSEC_CONNECT_BASE);			
	printf("WLAN_REASON_CODE_MSMSEC_END %d\n\n", WLAN_REASON_CODE_MSMSEC_END);			

	printf("WLAN_REASON_CODE_RESERVED_BASE %d\n", WLAN_REASON_CODE_RESERVED_BASE);			
	printf("WLAN_REASON_CODE_RESERVED_END %d\n\n", WLAN_REASON_CODE_RESERVED_END);			
	
	printf("WLAN_REASON_CODE_NETWORK_NOT_AVAILABLE %d\n", WLAN_REASON_CODE_NETWORK_NOT_AVAILABLE);			


	//WLAN_REASON_CODE_BASE 131072

	//WLAN_REASON_CODE_AC_BASE 131072
	//WLAN_REASON_CODE_AC_CONNECT_BASE 163840
	//WLAN_REASON_CODE_AC_END 196607

	//WLAN_REASON_CODE_PROFILE_BASE 524288
	//WLAN_REASON_CODE_PROFILE_CONNECT_BASE 557056
	//WLAN_REASON_CODE_PROFILE_END 589823

	//WLAN_REASON_CODE_MSM_BASE 196608
	//WLAN_REASON_CODE_MSM_CONNECT_BASE 229376
	//WLAN_REASON_CODE_MSM_END 262143

	//WLAN_REASON_CODE_MSMSEC_BASE 262144
	//WLAN_REASON_CODE_MSMSEC_CONNECT_BASE 294912
	//WLAN_REASON_CODE_MSMSEC_END 327679

	//WLAN_REASON_CODE_RESERVED_BASE 720896
	//WLAN_REASON_CODE_RESERVED_END 786431

	//WLAN_REASON_CODE_NETWORK_NOT_AVAILABLE 163851
	//WLAN_REASON_CODE_PROFILE_CHANGED_OR_DELETED 163852
	//WLAN_REASON_CODE_KEY_MISMATCH 163853
	//WLAN_REASON_CODE_PROFILE_NOT_COMPATIBLE 131074
	//WLAN_REASON_CODE_TOO_MANY_SECURITY_ATTEMPTS 229394
	//WLAN_REASON_CODE_MSMSEC_KEY_SUCCESS_TIMEOUT 294917
	//WLAN_REASON_CODE_MSMSEC_G1_MISSING_KEY_DATA 294924
	//WLAN_REASON_CODE_MSMSEC_PSK_MISMATCH_SUSPECTED 294932
	//WLAN_REASON_CODE_MSMSEC_PROFILE_INVALID_KEY_INDEX 262145
	//WLAN_REASON_CODE_USER_CANCELLED 229377
	//WLAN_REASON_CODE_MSMSEC_CANCELLED：294929
	//WLAN_REASON_CODE_PROFILE_MISSING 524290

	printf("WLAN_REASON_CODE_PROFILE_CHANGED_OR_DELETED %d\n", WLAN_REASON_CODE_PROFILE_CHANGED_OR_DELETED);    
	printf("WLAN_REASON_CODE_KEY_MISMATCH %d\n", WLAN_REASON_CODE_KEY_MISMATCH);					
	printf("WLAN_REASON_CODE_PROFILE_NOT_COMPATIBLE %d\n", WLAN_REASON_CODE_PROFILE_NOT_COMPATIBLE);				

	printf("WLAN_REASON_CODE_TOO_MANY_SECURITY_ATTEMPTS %d\n", WLAN_REASON_CODE_TOO_MANY_SECURITY_ATTEMPTS);		
	printf("WLAN_REASON_CODE_MSMSEC_KEY_SUCCESS_TIMEOUT %d\n", WLAN_REASON_CODE_MSMSEC_KEY_SUCCESS_TIMEOUT);		
	printf("WLAN_REASON_CODE_MSMSEC_G1_MISSING_KEY_DATA %d\n",			WLAN_REASON_CODE_MSMSEC_G1_MISSING_KEY_DATA);		
	printf("WLAN_REASON_CODE_MSMSEC_PSK_MISMATCH_SUSPECTED %d\n",		WLAN_REASON_CODE_MSMSEC_PSK_MISMATCH_SUSPECTED);	
	printf("WLAN_REASON_CODE_MSMSEC_PROFILE_INVALID_KEY_INDEX %d\n",	WLAN_REASON_CODE_MSMSEC_PROFILE_INVALID_KEY_INDEX);	

	printf("WLAN_REASON_CODE_USER_CANCELLED %d\n", WLAN_REASON_CODE_USER_CANCELLED);    //229377
	printf("WLAN_REASON_CODE_MSMSEC_CANCELLED：%d\n", WLAN_REASON_CODE_MSMSEC_CANCELLED);    //229377

	printf("WLAN_REASON_CODE_PROFILE_MISSING %d\n", WLAN_REASON_CODE_PROFILE_MISSING);	//524290


	//1. start monitor Wifi status
	CWifiMgr::getInstance().RegisteCallback((WLAN_NOTIFICATION_CALLBACK)OnNotificationCallback, true);

	while (true)
	{
		_kbhit();
		char ch = _getch();
		if (ch != 's')
			break;

		CWifiMgr::getInstance().Rescan();
	}
	CWifiMgr::getInstance().RegisteCallback((WLAN_NOTIFICATION_CALLBACK)OnNotificationCallback, false);
	LOG_TRACE("exit\n");
}
