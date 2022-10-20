// AutoRepair.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include <Windows.h>

#include "CWlanMgr.h"

void OnNotificationCallback(PWLAN_NOTIFICATION_DATA data, PVOID context)
{
	if (data != NULL && data->NotificationSource == WLAN_NOTIFICATION_SOURCE_ACM)
	{
		DWORD ncode = data->NotificationCode;
		LOG_TRACE(L"OnNotificationCallback -> code = %d", ncode);// 日志记录OnNotificationCallback -> code = 
		// std::cout << "NotificationCode -> " << data->NotificationCode << "; wlanNotifyChange = " << wlanNotifyChange << std::endl;
		switch (ncode)
		{
		case wlan_notification_acm_start:// 0 已启动
		case wlan_notification_acm_autoconf_enabled:// 1 启用自动连接
		case wlan_notification_acm_autoconf_disabled:// 2 禁用自动连接
		case wlan_notification_acm_background_scan_enabled:// 3 启动后台扫描
		case wlan_notification_acm_background_scan_disabled:// 4 禁用后台扫描
		case wlan_notification_acm_bss_type_change:// 5 bbs类型更改
		case wlan_notification_acm_power_setting_change:// 6 电源更改
		case wlan_notification_acm_scan_complete:// 7 扫描完成
		case wlan_notification_acm_scan_fail:// 8 扫描失败
		case wlan_notification_acm_filter_list_change:// 12 过滤列表更新
		case wlan_notification_acm_profile_change:// 15 profile更改
		case wlan_notification_acm_profile_name_change:// 16 profile名字更改
		case wlan_notification_acm_profiles_exhausted:// 17 profile文件耗尽
		case wlan_notification_acm_network_not_available:// 18 网络不可用
		case wlan_notification_acm_adhoc_network_state_change:// 22 网络状态改变
		case wlan_notification_acm_profile_unblocked:// 23 电脑解锁
		case wlan_notification_acm_profile_blocked:// 25 配置文件被阻止
		case wlan_notification_acm_screen_power_change:// 24 屏幕电源更改
			LOG_TRACE(L"notification code -> %d", ncode);
			break;
		case wlan_notification_acm_connection_start:// 9 开始连接
			printf("connection start, to set connecttype = 2, menu = 9.\n");
			LOG_INFO(L"$152$ wlan connection start. code = 9");
			connectType = 2;
			break;
		case wlan_notification_acm_disconnecting:// 20 断开中
			LOG_INFO(L"$153$ wlan disconnecting, code = 20");
			LOG_TRACE(L"wlan_notification_acm_disconnecting");
			printf("disconnecting, to set connecttype = 2, menu = 20.\n");
			connectType = 2;
			break;
			//case wlan_notification_acm_profile_change:// 15 profile更改
			//	LOG_TRACE(L"profile is change, update wlan info.");// to update wlaninfo
			//	CWlanManager::GetInstance().UpdateAvailableWlans();
			//	LOG_TRACE(L"update wlan success.");
			//	break;
		case wlan_notification_acm_connection_complete:// 10 完成连接
			if (checkExtranet())
			{
				LOG_TRACE(L"report big data repair success 11");
				sendBigDataToServer(1);
				CWlanManager::GetInstance().AddConnectCount();
				connectType = 1;
				CWlanManager::GetInstance().GetWlanSpeed(true);// reset wlan speed
				sendBigDataToServer(1);
				LOG_TRACE(L"connection complete.");
				LOG_INFO(L"$154$ wlan is connect, report & add connect count.");
			}
			else
			{
				LOG_TRACE(L"report big data repair success 00");
				sendBigDataToServer(0);
				LOG_INFO(L"$155$ wlan is connect, but not internet. can't add connect count.");
			}
			LOG_TRACE(L"connect success, to update profile.");
			break;
		case wlan_notification_acm_connection_attempt_fail:// 11 尝试连接失败
		{
			DWORD dStatus2 = 0;
			CWlanManager::GetInstance().GetSmartWirelessStatus(dStatus2);
			if (!checkExtranet() && dStatus2 == 2)
			{
				LOG_INFO(L"$156$ connection fail, wlan recovery = true, not internet, do wlan recovery. code = 11.");
				LOG_TRACE(L"connect error, set connectType menu = 11");
				printf("connect error. menu = 11\n");
				connectType = 3;
			}
			else
			{
				LOG_INFO(L"$157$ connection fail, can't recovery.");
				LOG_TRACE(L"connect error, but has internet???");
			}
		}
		break;
		case wlan_notification_acm_disconnected:// 21 已断开连接
			isSERecovery = false;// 重置状态，防止多加计数
			LOG_TRACE(L"not user disconnect, to repair wlan. connectType = %d", connectType);
			if (CWlanManager::GetInstance().CheckIsUserDisconnect())
			{
				LOG_INFO(L"$158$ wlan event check is user disconnect, can't recovery.");
				LOG_TRACE(L"用户断开状态，标记4终止活动，等待手动触发");
				connectType = 4;// 无网络的情况
				LOG_TRACE(L"is user disconnect. can't to recovery.");
			}
			else
			{
				if (connectType == 2)
				{
					LOG_INFO(L"$159$ in connection || disconnection, can't recovery.");
					LOG_TRACE(L"disconnecting/connection_start ,not to recovery.");
					connectType = 3;
				}
				else
				{
					LOG_INFO(L"$160$ not userdisconnect, do wlan recovery.");
					LOG_TRACE(L"not userdisconnect, to recovery wlan.");
					if (CWlanManager::GetInstance().WlanRecovery())// 恢复成功，在连接成功的地方标记成1
					{
						LOG_INFO(L"$161$ wlan recovery success.");
					}
					else
					{
						//LOG_INFO(L"$162$ first wlan recovery error. do deep recovery.");
						//if (!CWlanManager::GetInstance().ManualRepairSilent())
						//{
						//	LOG_INFO(L"$163$ second wlan recovery error. set recovery sign, do recovery thread.");
						//	LOG_TRACE(L"connect error. repair error 00");
						//	connectType = 3;// 无网络的情况
						//}
					}
					if (!checkExtranet())
					{
						connectType = 3;// 无网络的情况
					}
				}
			}
			//DoDisconnectedAction();
			break;
		case wlan_notification_acm_scan_list_refresh:// 26 刷新wlan列表
			//DoRefreshAction();
			if (connectType == 3 || connectType == 0 || connectType == 5)// 如果刷新出网络，判断是否做一次恢复
			{
				LOG_INFO(L"$164$ recovery sign is true. do recovery again.");
				LOG_TRACE(L"no wlan connect, recovery the wlan type = %d.", connectType);
				isSERecovery = true;
				//if (CWlanManager::GetInstance().CheckIsUserDisconnect())
				//{
				if (!checkExtranet())
				{
					LOG_TRACE(L"net error, to recovery wlan.");
					// do connection
					if (CWlanManager::GetInstance().WlanRecovery())
					{
					}
					//else
					//{
					//	if (CWlanManager::GetInstance().ManualRepairSilent())
					//	{
					//	}
					//}
				}
				else
				{
					connectType = 1;
					LOG_TRACE(L"has internet.");
				}
				//}
			}
			else if (connectType == 2 || connectType == 4)// 中间状态或者用户手动断开，不作重连
			{
				LOG_INFO(L"$165$ recovery sign is false, can't recovery.");
				LOG_TRACE(L"can't to repair. type = %d", connectType);
			}
			//else
			//{
			//	LOG_INFO(L"$166$ recovery error.");
			//	LOG_TRACE(L"refresh can't repair.");
			//}//
			break;
		case wlan_notification_acm_interface_removal:// 14 接口删除
		case wlan_notification_acm_end:// 27 停止wlan发现，常见于wlan开关关闭，驱动异常，网卡禁用，服务停止等
			printf("end | removal..\n");
			LOG_TRACE(L"notification code -> %d", ncode);
			break;
		case wlan_notification_acm_interface_arrival:// 13 接口到达
		case wlan_notification_acm_network_available:// 19 网络可用
			printf("wlan_notification_acm_interface_arrival\n");
			LOG_INFO(L"$168$ network available, update wlanlist.");
			//CWlanManager::GetInstance().UpdateAvailableWlans();
			//if (connectType != 3 && !CWlanManager::GetInstance().CheckIsUserDisconnect())
			//{
			//	printf("not userdisconnect, set connect type = 3.\n");
			//	//connectType = 3;
			//}
			break;
		default:
			break;
		}
	}
}

int main()
{
    CWlanMgr::getInstance().RegisteCallback(OnNotificationCallback);

    std::cout << "Hello World!\n";
}
