#include "CWlanManager.h"
//#include "log/log.h"
//#include "CIPPing.h"
//#include "Libcommon.h"
//#include "SESmartWirelessPlugin.h"
//#include "CWlanRepair.h"
//#include "CStringHelper.h"
//#include "BigData.h"
#include <thread>
#include <winternl.h>
#include <mutex>
//#include "../../Libsrc/libcommon/PDHHelper.h"
//#include <CIPDetect.h>

#pragma comment(lib, "wlanapi.lib")

#define MANUAL_REPAIR_MAX_STEP 5
#define PDH_CPU_INFORMATION_IDLE_MONITOR _T("\\Processor Information(_Total)\\% Idle Time")
bool isManualRepair = false;// 手动修复中
int repairStep = 0;// 手动修复到第几步了
bool inRepair = false;
bool inGetSpeed = false;
//CriticalSection g_cs;
bool g_bCPUUsageFirst = true;
CPUTimeInfo g_CpuTimeInfo = { 0 };
/// <summary>
/// 0=默认状态
/// 1=连接成功结束
/// 2=连接和断开中间状态，不做重连，刷新，删除等判断
/// 3=断开成功结束
/// 4=用户断开标记，防止异常
/// 5=禁用驱动
/// </summary>
int connectType = 0;
bool isSERecovery = false;
void sendBigDataToServer(int repairStatus);
#pragma region Common Method
bool WLAN_SIGNAL_SORT(const WINFO& v1, const WINFO& v2)
{
	return v1.nSignalValue > v2.nSignalValue;//降序  
}
const DWORD randomNum(DWORD minNum = 1200, int maxNum = 2500)
{
	int intervalNum = maxNum - minNum;
	return minNum + (rand() % intervalNum);
}
bool utf8ToUnicode(CString& str, const char* pUTF8Text)
{
	if (NULL == pUTF8Text)
	{
		return FALSE;
	}

	int  unicodeLen = ::MultiByteToWideChar(CP_UTF8, 0, pUTF8Text, -1, NULL, 0);

	wchar_t* pUnicode = NULL;

	try
	{
		pUnicode = new  wchar_t[unicodeLen + 1];
	}
	catch (...)
	{
		return FALSE;
	}

	MultiByteToWideChar(CP_UTF8, 0, pUTF8Text, -1, static_cast<LPWSTR>(pUnicode), unicodeLen);

	str = pUnicode;

	delete[]pUnicode;
	return TRUE;
}
#pragma endregion
#define FLIGHT_MODE_PATH L"SYSTEM\\CurrentControlSet\\Control\\RadioManagement\\SystemRadioState"
#define FLIGHT_MODE_PROPERTY L""
bool isFlightMode()
{
	DWORD flightmode = 0;
	CRegHelper::GetRegistryValue(HKEY_LOCAL_MACHINE, FLIGHT_MODE_PATH, FLIGHT_MODE_PROPERTY, flightmode);
	LOG_TRACE(L"GetFlightMode status = %d", flightmode);
	LOG_INFO(L"$130$ get flightmode = %d.", flightmode);
	return flightmode == 1;
}
// 外网校验
bool checkExtranet()
{
	// ping baidu
	int ret1 = CPing::GetInstance()->Ping("110.242.68.4", 3, 2);
	if (ret1 > 0)
	{
		return true;
	}
	//// ping bing
	int ret2 = CPing::GetInstance()->Ping("202.89.233.101", 3, 2);
	return ret2 > 0;
}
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
CWlanManager::CWlanManager()
{
	CRegHelper::GetCurUserRegValue(SMART_WIRELESS_REG_PATH, SMART_WIRELESS_REG_PROPERTY, smartStatus);
	LOG_TRACE(L"wlan status = %d", smartStatus);
	if (smartStatus == 2)
	{
		LOG_INFO(L"$101$ wlan init enable wifi recovery.");
		getAvailableWlans();// 获取一次网络，用作自动连接使用

		auto backMethod = []()
		{
			// adapter backing
			if (CWlanRepair::GetInstance().CheckoutWlanAdapter())
			{
				LOG_INFO(L"$103$ wlan adapter file not exist, back adapter driver.");
				CWlanRepair::GetInstance().BackWlanAdapter();
			}
			else
			{
				LOG_INFO(L"$104$ wlan adapter file exist.");
			}
			// host backing

			// dns backing

			// proxy backing

		};
		thread backThread(backMethod);
		backThread.detach();
		auto netCheckMethod = [&]()// 恢复线程
		{
			if (!checkExtranet())// 没网重连网
			{
				LOG_INFO(L"$105$ no internet, do wlan recovery.");
				LOG_TRACE(L"create smartwireless plugin, no internet, to connect.");
				if (WlanRecovery())
				{
					LOG_TRACE(L"wireless init -> connect success.");
				}
				//else
				//{
				//	LOG_TRACE(L"wireless init -> connect error.");
				//	ManualRepairSilent();
				//	LOG_TRACE(L"recovery error, to manual repair.");
				//}//
			}
			else
			{
				LOG_INFO(L"$105$ no internet, do wlan recovery.");
				connectType = 1;
				LOG_TRACE(L"has internet, can't recovery.");
				GetWlanSpeed(true);
			}
		};
		thread netCheckThread(netCheckMethod);
		netCheckThread.detach();
		SetAutoRepair(true);
	}
	else
	{
		LOG_INFO(L"$102$ wlan init disable wifi recovery.");
		LOG_TRACE(L"can't start auto repair thread stauts = %d .", smartStatus);
	}
	if (!CRegHelper::GetCurUserRegValue(SMART_WIRELESS_REG_PATH, SMART_WIRELESS_REG_SUCCESS_COUNT, successCount))// 查询连接次数
	{
		CRegHelper::GetCurUserRegValue(SMART_WIRELESS_REG_PATH_2, SMART_WIRELESS_REG_SUCCESS_COUNT, successCount);
	}
}
bool CWlanManager::HasInternetConnect()
{
	return checkExtranet();
}
bool CWlanManager::initialHandle()
{
	DWORD dwResult = 0;
	DWORD dwCurVersion = 0;
	DWORD dwMaxClient = 2;
	if (m_wlanHandle == NULL)
	{
		if ((dwResult = WlanOpenHandle(dwMaxClient, NULL, &dwCurVersion, &m_wlanHandle)) != ERROR_SUCCESS)
		{
			LOG_INFO(L"$106$ init wlan recovery error.");
			LOG_TRACE(L"open wlan error，can't servers: ");
			// std::cout << "open wlan error，can't servers" << std::endl;
			m_wlanHandle = NULL;
			return false;
		}
		else
		{
			LOG_INFO(L"$107$ init wlan recovery success.");
		}
	}
	return true;
}
bool CWlanManager::GetSmartWirelessStatus(DWORD& status)
{
	status = smartStatus;
	return true;
}
bool CWlanManager::SetSmartWirelessStatus(DWORD status)
{
	smartStatus = status;
	return CRegHelper::SetRegistryValue(HKEY_CURRENT_USER,
		SMART_WIRELESS_REG_PATH,
		SMART_WIRELESS_REG_PROPERTY,
		status);
}
bool CWlanManager::registerCallback(bool isRegister)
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
bool CWlanManager::SetAutoRepair(bool enable)// 20220412启动时，初始化接口，否则不初始化
{
	if (enable)
	{
		LOG_INFO(L"$108$ ui set wifi recovery = true.");
		if (connectType == 3 || connectType == 0)// 20220621 手动断开后2-10分钟会连接触发调度的时候，如果非用户断开连接，做重连
		{
			LOG_TRACE(L"ctype = %d, do recovery wlan.", connectType);
			if (checkExtranet())
			{

			}
			else
			{
				LOG_INFO(L"$110$ no internet, do recovery.");
				if (WlanRecovery())
				{
					LOG_TRACE(L"recovery success.");
				}
				//else
				//{
				//	LOG_TRACE(L"recovery error. repair other.");
				//	ManualRepairSilent();
				//}//
			}
		}
		else
		{
			LOG_TRACE(L"ctype = %d, can't to recovery wlan.", connectType);
		}
		return registerCallback(true);// register callback
	}
	else
	{
		LOG_INFO(L"$109$ ui set wifi recovery = false.");
		return registerCallback(false);// unregister callback
	}
}
CWlanManager::~CWlanManager()
{

}
bool CWlanManager::ConnectWiFi(WINFO wInfo)
{
	LOG_TRACE(L"connect best ap.");
	return connectWiFi(wInfo);
}
/// <summary>
/// send msg status 3
/// </summary>
/// <param name="isAll"></param>
void sendErrorToUI(bool isAll = false)
{
	if (isAll)
	{
		isManualRepair = false;
		for (int i = repairStep; i <= MANUAL_REPAIR_MAX_STEP; i++)
		{
			CSSmartWirelessPlugin::GetInstance()->WirelessStatusResponse(i, 3);// Error
		}
	}
	else
	{
		CSSmartWirelessPlugin::GetInstance()->WirelessStatusResponse(repairStep, 3);// Error
	}
}
/// <summary>
/// send msg status 2
/// </summary>
/// <param name="isAll"></param>
void sendSuccessToUI(bool isAll = false)
{
	if (isAll)
	{
		isManualRepair = false;
		for (int i = repairStep; i <= MANUAL_REPAIR_MAX_STEP; i++)
		{
			CSSmartWirelessPlugin::GetInstance()->WirelessStatusResponse(i, 2);// Success
		}
	}
	else
	{
		CSSmartWirelessPlugin::GetInstance()->WirelessStatusResponse(repairStep, 2);// Success
	}
}
/// <summary>
/// send msg status 1
/// </summary>
void sendNextToUI()
{
	CSSmartWirelessPlugin::GetInstance()->WirelessStatusResponse(repairStep, 1);
	LOG_TRACE(L"Next step %d", repairStep);
}
bool CWlanManager::WlanRecovery()
{
	bool connectSuccess = false;
	if (checkExtranet())
	{
		LOG_TRACE(L"connect success.");
		return true;
	}
	else
	{
		do
		{
			// 连接上一次网络
			if (!lastWlan.cstrSSID.IsEmpty())
			{
				LOG_TRACE(L"has last wlan, to connect");
				if (connectWiFi(lastWlan))
				{
					LOG_TRACE(L"connect last wlan success.");
					connectSuccess = true;
					break;
				}
			}
			LOG_TRACE(L"last wlan connect error. to get new wlanlist.");
			// 连接网络之前，刷新网络信息
			if (canConnectWlans.size() == 0)
				getAvailableWlans();
			// 连接信号最好的网络
			int index = 0;
			while (true)
			{
				WINFO wlan1;
				if (getBestWlanInfo(wlan1, index))
				{
					LOG_INFO(L"$111$ get best wlan success. index = %d, ssid = %s", index, CommonHelper::ConvertUtf8ToLocal(CommonHelper::ConvertLocalToUtf8(wlan1.cstrSSID).c_str()));
					int count = 3;// 3次连接
					while (count > 0)
					{
						if (connectWiFi(wlan1))
						{
							connectSuccess = true;
							LOG_INFO(L"$112$ connect best wlan success.");
							LOG_TRACE(L"connect %S success", wlan1.cstrSSID);
							lastWlan = wlan1;
							break;
						}
						Sleep(300);// 延时300ms，再做第二次check
						count--;
					}
					if (connectSuccess)
					{
						LOG_TRACE(L"connect %S success", wlan1.cstrSSID);
						break;
					}
					else
					{
						index++;
						LOG_TRACE(L"connect %d wlan error, to connect next wlan", index);
					}
					Sleep(300);// 延时300ms，再做第二次check
				}
				else
				{
					LOG_TRACE(L"can't has wlan info");
					break;
				}
			}
		} while (false);
	}
	list.clear();

	isSERecovery = true;
	return connectSuccess;
}
bool sendResetMsgToUI(bool isAll = false)
{
	if (isAll)
	{
		isManualRepair = false;
		for (int i = repairStep; i <= MANUAL_REPAIR_MAX_STEP; i++)
		{
			CSSmartWirelessPlugin::GetInstance()->WirelessStatusResponse(i, 4);// Reset
		}
	}
	else
	{
		CSSmartWirelessPlugin::GetInstance()->WirelessStatusResponse(repairStep, 4);// Reset
	}
	return true;
}
bool CWlanManager::ManualRepair()
{
	if (isManualRepair)
	{
		LOG_INFO(L"$410$ in manualrepair, not do again");
		LOG_TRACE(L"manual repair is action, wait again");
		return false;
	}
	else
	{
		try
		{
			isManualRepair = true;
			bool isflight = false;
			// case 0 硬件修复
			repairStep = 0;
#pragma region 硬件修复
			sendNextToUI();// Next 0 硬件
			Sleep(randomNum());
			//if (isFlightMode())// 飞行模式标记
			//{
			//	isflight = true;
			//}
			int loccode = CWlanRepair::GetInstance().LocalConfigRepair();
			int hwstatus = CWlanRepair::GetInstance().HardwareRepair();
			if (hwstatus == 0 ||
				hwstatus == 3)
			{
				LOG_INFO(L"$411$ hardwarerepair success.");
				if (WlanRecovery())
				{
					LOG_INFO(L"$499$ wlan recovery success.");
					LOG_TRACE(L"wifi recovery success.");
				}
				sendSuccessToUI();
				LOG_TRACE(L"0 ManualRepair success, %d", hwstatus);
			}
			else if (hwstatus == 1)
			{
				LOG_INFO(L"$412$ hardwarerepair success, will be reset.");
				sendResetMsgToUI();
				LOG_TRACE(L"0 ManualRepair success %d, reset pc", hwstatus);
			}
			else
			{
				LOG_INFO(L"$413$ hardwarerepair error.");
				sendErrorToUI();// 错误
			}
#pragma endregion
			// case 1 路由修复
			repairStep = 1;
#pragma region 路由修复
			sendNextToUI();// Next 1 路由器
			Sleep(randomNum());
			if (CWlanRepair::GetInstance().RouterRepair())
			{
				LOG_INFO(L"$414$ router repair success.");
				//if (autoConnectWifi())
				//{
				//	LOG_TRACE(L"1 ManualRepair Success, ");
				//}
				sendSuccessToUI();
			}
			else
			{
				LOG_INFO(L"$415$ router repair error.");
				sendErrorToUI();// 错误
			}
#pragma endregion
			// case 2 ip地址校验
			repairStep = 2;
#pragma region ip地址校验
			sendNextToUI();// Next 2 IP地址
			Sleep(randomNum());
			if (CWlanRepair::GetInstance().IPRepair())
			{
				LOG_INFO(L"$416$ ip repair success.");
				if (WlanRecovery())
				{
					LOG_INFO(L"$499$ wlan recovery success.");
					LOG_TRACE(L"2 ManualRepair Success, ");
				}
				sendSuccessToUI();
			}
			else
			{
				if (checkExtranet())
				{
					LOG_INFO(L"$417$ ip repair error, but has internet.");
					sendSuccessToUI();// 如果成功，就不发信息了。
				}
				else
				{
					LOG_INFO(L"$418$ ip repair error.");
					sendErrorToUI();// 错误
				}
			}
#pragma endregion
			//
			// case 3 本地配置
			repairStep = 3;
#pragma region 本地配置
			sendNextToUI();// Next 3 本地配置
			Sleep(randomNum());
			int lMode = CWlanRepair::GetInstance().LocalConfigRepair();
			if (CWlanRepair::GetInstance().wlansvc_reset)
			{
				LOG_INFO(L"$419$ WlanSvc reset success.");
				LOG_TRACE(L"reset svc, reset wlan handle");
				CWlanRepair::GetInstance().wlansvc_reset = false;
				if (m_wlanHandle)
				{
					LOG_INFO(L"$420$ manual repair, reset wlan handle.");
					WlanCloseHandle(m_wlanHandle, NULL);
					m_wlanHandle = NULL;
				}
			}
			if (lMode == 0)// 没有问题的时候，使用上次代码
			{
				lMode = loccode;// 记录上次代码
			}
			if (lMode == 0)
			{
				LOG_INFO(L"$421$ local config repair success.");
				if (WlanRecovery())
				{
					LOG_INFO(L"$499$ wlan recovery success.");
					LOG_TRACE(L"3 ManualRepair Success, ");
				}
				sendSuccessToUI();
			}
			else if (lMode == 2 || lMode == 4)
			{
				LOG_INFO(L"$422$ local config svc | wlan error.");
				sendErrorToUI();// 错误
			}
			else if (lMode == 3)
			{
				LOG_INFO(L"$423$ local config host success.");
				CSSmartWirelessPlugin::GetInstance()->WirelessStatusResponse(repairStep, 5);// host repair success.
			}
			else if (lMode == 6)
			{
				LOG_INFO(L"$424$ local config host error.");
				CSSmartWirelessPlugin::GetInstance()->WirelessStatusResponse(repairStep, 6);// host repair error.
			}
			else if (lMode == 5)// flight mode error.
			{
				LOG_INFO(L"$425$ local config flight mode.");
				sendResetMsgToUI();
			}
#pragma endregion

			// case 4 网络代理
			repairStep = 4;
#pragma region 代理检测
			sendNextToUI();// Next 4 网络代理
			Sleep(randomNum());
			if (CWlanRepair::GetInstance().ProxyRepair())
			{
				LOG_INFO(L"$426$ proxy success.");
				if (WlanRecovery())
				{
					LOG_INFO(L"$499$ wlan recovery success.");
					LOG_TRACE(L"4 ManualRepair Success, ");
				}
				else
				{
					LOG_TRACE(L"4 manual repair success, connect error:");
					//return false;
				}
				sendSuccessToUI();
			}
			else
			{
				LOG_INFO(L"$427$ proxy error.");
				LOG_TRACE(L"4 proxy repair error.");
				//SendErrorToUI();// 错误
				sendSuccessToUI();
			}
#pragma endregion
			// case 5 上网流程度
			repairStep = 5;
#pragma region 上网流畅度
			sendNextToUI();// Next 5上网流程度
			Sleep(randomNum());
			if (WlanRecovery())
			{
				if (checkExtranet())
				{
					LOG_INFO(L"$499$ wlan recovery success.");
					LOG_TRACE(L"5 ManualRepair Success, ");
					sendSuccessToUI(true);// 当能联网得时候，发送全部内容
				}
				else
				{
					LOG_INFO(L"$428$ wlan recovery success, no internet.");
					LOG_TRACE(L"5 connect success, no internet. disable net.");
					sendResetMsgToUI();// 无连接成功但无外网
				}
			}
			else
			{
				LOG_INFO(L"$429$ wlan recovery error.");
				// 检测失败
				sendErrorToUI();// 错误
			}
#pragma endregion
		}
		catch (const std::exception&)
		{
			LOG_INFO(L"$498$ manual repair catch.");
			LOG_TRACE(L"5 ManualRepair Error");
		}
		isManualRepair = false;
	}
}
bool CWlanManager::ManualRepairSilent()
{
	bool rapairStatus = false;
	try
	{
		if (isFlightMode())
		{
		}
		else
		{
			// case 0 硬件修复
			Sleep(100);
			LOG_TRACE(L"to repair hardware recovery device & reset device.");
			if (CWlanRepair::GetInstance().HardwareRepair())
			{
				LOG_INFO(L"$460$ hardware success. update wlans.");
				getAvailableWlans();// 刷新网络
			}
			// case 1 路由修复
			Sleep(100);
			CWlanRepair::GetInstance().RouterRepair();
			// case 2 ip地址校验
			Sleep(100);
			if (CWlanRepair::GetInstance().IPRepair() && WlanRecovery())
			{
				LOG_INFO(L"$461$ ip success. recovery wlan.");
				LOG_TRACE(L"2 ManualRepairSilent Success, ");
			}

			//
			// case 3 本地配置
			Sleep(100);
			if (CWlanRepair::GetInstance().LocalConfigRepair() && WlanRecovery())
			{
				LOG_INFO(L"$462$ local success. recovery wlan.");
				LOG_TRACE(L"3 ManualRepair Success, ");
			}
			else
			{
				LOG_INFO(L"$463$ local error. recovery wlan.");
			}

			// case 4 网络代理
			Sleep(100);
			if (CWlanRepair::GetInstance().ProxyRepair() && WlanRecovery())
			{
				LOG_INFO(L"$464$ proxy success. recovery wlan.");
				LOG_TRACE(L"4 ManualRepairSilent Success, ");
			}
			else
			{
				LOG_INFO(L"$465$ proxy error. recovery wlan.");
				LOG_TRACE(L"proxy repair error.");
			}
			// case 5 上网流程度
			Sleep(100);
			if (WlanRecovery())
			{
				LOG_INFO(L"$499$ wlan recovery success.");
				LOG_TRACE(L"1 ManualRepairSilent Success, ");
			}
			else
			{
				LOG_INFO(L"$466$ wlan recovery error.");
				LOG_TRACE(L"1 ManualRepairSilent Error, ");
			}
		}
		rapairStatus = checkExtranet();
		LOG_TRACE(L"end manualrepairsilent, to checkExtranet. result= %d", rapairStatus);
	}
	catch (const std::exception&)
	{
		LOG_INFO(L"$498$ manual repair catch.");
		LOG_TRACE(L"ManualRepairSilent Error");
	}
	return rapairStatus;
}
bool CWlanManager::GetIsManualConnect()
{
	if (lastWlan.cstrSSID.IsEmpty())
	{
		return false;
	}
	return isManualConnect(lastWlan);
}
bool CWlanManager::isManualConnect(WINFO wlanInfo)
{
	bool userDisconnect = false;
	if (wlanInfo.cstrSSID.IsEmpty())
	{
		LOG_TRACE(L"check is user dissconnect error. no last wlan.");
		return true;// 如果无上次连接记录，直接判断不需要连接场景
	}
	LPWSTR pfile;
	//wifi系统配置文件
	DWORD dwFlags = WLAN_PROFILE_GET_PLAINTEXT_KEY | WLAN_PROFILE_USER;
	DWORD dwGrantedAccess = WLAN_READ_ACCESS;
	DWORD dwResult = WlanGetProfile(m_wlanHandle,
		&wlanInfo.wlanGuid,
		wlanInfo.cstrSSID,
		NULL,
		&pfile,
		&dwFlags,
		&dwGrantedAccess);
	if (dwResult == ERROR_SUCCESS)
	{
		//获取密码
		CString cstrXml = pfile;
		// 判断是否用户手动断开，如果手动断开就可以了
		int n = cstrXml.Find(_T("<connectionMode>"));
		if (n != -1)
		{
			int l = cstrXml.Find(_T("</connectionMode>"));
			CString strKey = CString(((LPCTSTR)cstrXml) + n + 16, l - (n + 16));
			if (strKey == "manual")
			{
				//LOG_INFO(L"$113$ profile is manual mode.");
				userDisconnect = true;
			}
		}

		pfile = NULL;
	}
	else
	{
		userDisconnect = wlanInfo.isManualConnect;
		LOG_TRACE(L"is manual connect status = %d", userDisconnect);
	}
	return userDisconnect;
}

bool CWlanManager::CheckIsUserDisconnect()
{
	if (IsUserDisconnect())
	{
		LOG_TRACE(L"user click disconnect.");
		return true;
	}
	else
	{

	}
	// 判断用户断网标记
	if (isFlightMode())// 飞行模式
	{
		LOG_TRACE(L"user click flight mode.");
		return true;
	}
	int radioStatus = -1;
	if (CWlanRepair::GetInstance().GetRadioState(radioStatus) && radioStatus == 0)// 用户关闭Wlan开关
	{
		LOG_TRACE(L"user click wlan radio.");
		return true;
	}
	return false;
}
void sendBigDataToServer(int repairStatus)
{
	if (DATASDK::LM_TrackEvent)
	{
		CString strValue;
		strValue.Format(L"%d", repairStatus);
		DATASDK::DataParam pm[] = { { _T("Value"),strValue.GetBuffer() } };
		int ret1 = LM_TrackEvent(L"Report", L"SW0001", L"SmartEngine", 1, _countof(pm), pm);
		LOG_INFO(_T("report SW0001 result = %d; status = %d."), ret1, repairStatus);
		Sleep(200);
	}
}
time_t lastTime = 0;
bool CWlanManager::saveWlanConnectCount()
{
	time_t ntime = time(0);
	if (ntime - lastTime > 5)
	{
		successCount += 1;
		LOG_TRACE(L"Save wlan connect count %d success", successCount);
		lastTime = ntime;
		bool ret= CRegHelper::SetRegistryValue(HKEY_CURRENT_USER,
			SMART_WIRELESS_REG_PATH,
			SMART_WIRELESS_REG_SUCCESS_COUNT,
			(DWORD)successCount);
		CSSmartWirelessPlugin::GetInstance()->SendMsgToUI();
		return ret;
	}
	else
	{
		return false;
	}
}
bool CWlanManager::AddConnectCount()
{
	bool addResult = false;
	do
	{
		if (!initialHandle())// wlan recovery open
		{
			break;
		}
		if (!isSERecovery)// not user connect || not recovery
		{
			//if (IsUserConnect())
			//{
			//	isSERecovery = false;
			//	break;
			//}//
		}
		else
		{
			isSERecovery = false;
			saveWlanConnectCount();
		}

	} while (false);
	return addResult;
}
BOOL LPCTSR2GUID(LPCTSTR szGUID, GUID& Guid) {
	memset(&Guid, 0, sizeof(Guid));
	int nRet =
		_stscanf(szGUID,
			_T("%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x"),
			&Guid.Data1,
			&Guid.Data2,
			&Guid.Data3,
			&Guid.Data4[0], &Guid.Data4[1],
			&Guid.Data4[2], &Guid.Data4[3],
			&Guid.Data4[4], &Guid.Data4[5],
			&Guid.Data4[6], &Guid.Data4[7]
		);
	return (nRet == 11) ? TRUE : FALSE;
}
WCHAR* GBK2Unicode(const char* lpGBKStr)
{
	if (lpGBKStr == NULL)
		return L"";


	int cchWideChar = (int)strlen(lpGBKStr);
	wchar_t* lpUnicodeStr = new wchar_t[cchWideChar + 1];
	memset(lpUnicodeStr, '\0', sizeof(wchar_t) * (cchWideChar + 1));
	if (lpUnicodeStr) {
		MultiByteToWideChar(CP_ACP, 0, lpGBKStr, -1, lpUnicodeStr, cchWideChar);
	}

	return lpUnicodeStr;
}

string GUID2LPCTS(GUID Guid) {
	static TCHAR szBuf[65] = { 0 };
	_sntprintf(szBuf, 64, _T("%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X"),
		Guid.Data1,
		Guid.Data2,
		Guid.Data3,
		Guid.Data4[0], Guid.Data4[1],
		Guid.Data4[2], Guid.Data4[3], Guid.Data4[4], Guid.Data4[5], Guid.Data4[6], Guid.Data4[7]
	);
	string s1;
	s1 = CT2A(szBuf);
	return s1;
}
mutex g_userDissconnectMutex;
bool CWlanManager::IsUserDisconnect()
{
	g_userDissconnectMutex.lock();
	string outline;
	DWORD outCode;
	elog.reset();
	bool bret = CommonHelper::ExecuteDosCommand(ELOG_LINE, outline, NULL, &outCode);
	if (outline.size() > 0)
	{
		int beginPos = 0, endPos, nSize = strlen("\r\n"), oSize = outline.size();
		while ((endPos = outline.find("\r\n", beginPos, nSize)) != -1)
		{
			int len = endPos - beginPos;
			if (oSize > beginPos + len)
			{
				string rmsg = outline.substr(beginPos, len);
				beginPos = endPos + nSize;// 下一次开始点为这次结束点后
				if (rmsg.find("Event[") != -1)
				{
					if (elog.LogID.find("8001") != -1)// 如果当前网络是连接状态，就不是用户手动断开的场景
					{
						LOG_INFO(L"$114$ wlan event status in connect.");
						LOG_TRACE(L"wlan status is connect.");
						break;
					}
					else if (elog.LogID.find("8003") != -1)
					{
						//LOG_TRACE(L"is disconnect %s.", elog.LogReason.c_str());
						if (elog.LogReason.find("网络被用户断开") != -1 || elog.LogReason.find("The network is disconnected by the user") != -1)
						{
							LOG_INFO(L"$115$ wlan event status is user disconnect.");
							LOG_TRACE(L"is user disconnect.");
							elog.isUserDisconnect = true;
						}
						else
						{
							LOG_INFO(L"$116$ wlan event status not disconnect.");
							LOG_TRACE(L"not user disconnect.");
						}
						break;
					}
					else
					{
						elog.reset();
					}
				}
				else if (rmsg.find("Event ID:") != -1)
				{
					elog.LogID = rmsg.substr(rmsg.find(":") + 1);
				}
				else if (rmsg.find("原因:") != -1 || rmsg.find("Reason:") != -1)
				{
					elog.LogReason = rmsg.substr(rmsg.find(":") + 1);
					LOG_TRACE(L"104 = %s", GBK2Unicode(elog.LogReason.c_str()));
				}
			}
			else
			{
				LOG_TRACE(L"Length out of range.");
				elog.isUserDisconnect = false;
			}
		}
		/*int a = outline.find("\r\n", 0, 2);
		int b = outline.find("\r\n", a + 2, 2);
		int c = outline.find("\r\n", b + 2, 2);
		string a1 = outline.substr(0, a);
		string a2 = outline.substr(a + 2, b - a);
		string a3 = outline.substr(b + 2, c - b);*/
	}
	g_userDissconnectMutex.unlock();
	return elog.isUserDisconnect;
}
bool CWlanManager::getPasswordFromID(const GUID& wlanGuid, LPCWSTR wlanssid, CString& password)
{
	LPWSTR pfile;
	bool result = false;
	//wifi系统配置文件
	DWORD dwFlags = WLAN_PROFILE_GET_PLAINTEXT_KEY | WLAN_PROFILE_USER;
	DWORD dwGrantedAccess = WLAN_READ_ACCESS;
	DWORD dwResult = WlanGetProfile(m_wlanHandle,
		&wlanGuid,
		wlanssid,
		NULL,
		&pfile,
		&dwFlags,
		&dwGrantedAccess);
	if (dwResult == ERROR_SUCCESS)
	{
		//获取密码
		CString cstrXml = pfile;
		int nFirstIndex = cstrXml.Find(_T("<keyMaterial>"));
		if (nFirstIndex != -1)
		{
			int nLastIndex = cstrXml.Find(_T("</keyMaterial>"));
			CString strKey = CString(((LPCTSTR)cstrXml) + nFirstIndex + 13, nLastIndex - (nFirstIndex + 13));

			//解码key
			BYTE byteKey[1024] = { 0 };
			DWORD dwLength = 1024;
			DATA_BLOB dataOut, dataVerify;

			BOOL bRes = CryptStringToBinary(strKey, strKey.GetLength(), CRYPT_STRING_HEX, byteKey, &dwLength, 0, 0);

			if (bRes)
			{
				dataOut.cbData = dwLength;
				dataOut.pbData = (BYTE*)byteKey;

				if (CryptUnprotectData(&dataOut, NULL, NULL, NULL, NULL, 0, &dataVerify))
				{
					TCHAR str[MAX_PATH] = { 0 };
					//wsprintf(str, L"%hs", dataVerify.pbData);
					strKey = str;
				}
			}

			password = strKey;
		}
		pfile = NULL;
		result = true;
	}
	else if (dwResult == ERROR_NOT_FOUND)//如果没有找到配置文件
	{
		result = false;
		//说明这个ssid之前没有连接过
	}
	return result;
}
bool CWlanManager::getAvailableWlans()
{
	bool isConnected = false;
	lastWlan.WInfoClean();
	canConnectWlans.clear();
	//std::unique_lock<std::mutex> lock(m_mutex);
	if (!initialHandle())//初始化Wlanhandle
	{
		LOG_TRACE(L"GetWiFiList initial wlan handle failed");
		// std::cout << "initial wlan handle failed" << std::endl;
		return false;
	}
	DWORD dwResult = 0;
	PWLAN_INTERFACE_INFO_LIST pIfList = NULL;
	PWLAN_INTERFACE_INFO pIfInfo = NULL;
	WCHAR GuidString[39] = { 0 };

	PWLAN_AVAILABLE_NETWORK_LIST pBssList = NULL;
	PWLAN_AVAILABLE_NETWORK pBssEntry = NULL;

	unsigned int i, j;

	dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
	if (dwResult != ERROR_SUCCESS)
	{
		return false;
	}
	if (pIfList->dwNumberOfItems == 0)// 网卡数为0，wlan网卡禁用
	{
		// std::cout << "can't has device" << std::endl;
		LOG_TRACE(L"can't has device,enable wlan device");
		return false;
		//if (CWlanRepair::GetInstance().ResetWlanDevicePlus())
		//{
		//}
		//else
		//{
		//	LOG_TRACE(L"enable device error.");
		//	return false;
		//}//
	}
	for (i = 0; i < (int)pIfList->dwNumberOfItems; i++)
	{
		pIfInfo = (WLAN_INTERFACE_INFO*)&pIfList->InterfaceInfo[i];
		dwResult = WlanGetAvailableNetworkList(m_wlanHandle, &pIfInfo->InterfaceGuid, 2, NULL, &pBssList);

		if (dwResult != ERROR_SUCCESS)
		{
			// std::cout << "Wlan开关未开启" << std::endl;
			LOG_TRACE(L"Wlan开关未开启");
			return false;
		}

		for (j = 0; j < pBssList->dwNumberOfItems; j++)
		{
			pBssEntry = (WLAN_AVAILABLE_NETWORK*)&pBssList->Network[j];
			// PWLAN_AVAILABLE_NETWORK 
			WINFO info;

			//获取SSID
			char ssid[36];
			memcpy(ssid, pBssEntry->dot11Ssid.ucSSID, pBssEntry->dot11Ssid.uSSIDLength);
			ssid[pBssEntry->dot11Ssid.uSSIDLength] = 0;
			utf8ToUnicode(info.cstrSSID, ssid);

			//信号强度
			info.nSignalValue = pBssEntry->wlanSignalQuality;
			info.wlanGuid = pIfInfo->InterfaceGuid;
			//连接状态
			info.bLinked = pBssEntry->dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED;
			if (getPasswordFromID(pIfInfo->InterfaceGuid, info.cstrSSID, info.cstrPassword))// 找到配置文件，保存连接记录
			{
				canConnectWlans[info.cstrSSID] = info;
			}
			if (info.bLinked)// 正在连接的网络
			{
				info.isManualConnect = isManualConnect(info);
				lastWlan = info;
				isConnected = true;
			}
		}
	}

	return isConnected;
}
mutex getBestLock;
bool CWlanManager::getBestWlanInfo(WINFO& wlanInfo, int signalIndex)
{
	bool result = false;
	LOG_TRACE(L"get best wlan start.");
	if (canConnectWlans.size() <= 1 && !lastWlan.cstrSSID.IsEmpty())
	{
		wlanInfo = lastWlan;
		return true;
	}
	if (canConnectWlans.size() == 0)
	{
		LOG_TRACE(L"no wifi info.");
		return false;
	}
	if (list.size() == 0)
	{
		for (auto& kv : canConnectWlans)
		{
			list.push_back(kv.second);
		}
		sort(list.begin(), list.end(), WLAN_SIGNAL_SORT);
	}
	if (list.size() > signalIndex)
	{
		LOG_TRACE(L"wlan list = %d, seach count = %d", list.size(), signalIndex);
		printf("wlan list = %d, seach count = %d\n", list.size(), signalIndex);
		wlanInfo = list[signalIndex];
		list.clear();
		result = true;
	}
	LOG_TRACE(L"get best wlan end.");
	return result;
}
bool CWlanManager::isWlanConnected()
{
	if (!initialHandle())
	{
		PWLAN_INTERFACE_INFO_LIST pIfList = NULL;
		PWLAN_INTERFACE_INFO pIfInfo = NULL;
		int iRet = 0;
		DWORD dwResult = 0;
		WCHAR GuidString[40] = { 0 };
		int i;

		dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
		if (dwResult != ERROR_SUCCESS)
		{
			return FALSE;
		}
		else
		{
			for (i = 0; i < (int)pIfList->dwNumberOfItems; i++)
			{
				pIfInfo = (WLAN_INTERFACE_INFO*)&pIfList->InterfaceInfo[i];
				if (pIfInfo->isState == 1)// wlan is connected
				{
					return true;
				}
				else if (connectType == 2)// wlan is notify change.
				{
					return true;
				}
			}
		}
	}
	return false;
}
bool CWlanManager::connectWiFi(WINFO wInfo)
{
	bool result = false;
	if (!initialHandle())//初始化Wlanhandle
	{
		// std::cout << "ConnectWiFi initial wlan handle failed" << std::endl;
		LOG_TRACE(L"ConnectWiFi initial wlan handle failed");
		return false;
	}
	DWORD dwResult = 0;
	PWLAN_INTERFACE_INFO_LIST pIfList = NULL;
	PWLAN_INTERFACE_INFO pIfInfo = NULL;
	WCHAR GuidString[39] = { 0 };

	PWLAN_AVAILABLE_NETWORK_LIST pBssList = NULL;
	PWLAN_AVAILABLE_NETWORK pBssEntry = NULL;

	unsigned int i, j;

	dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
	if (dwResult != ERROR_SUCCESS)
	{
		return false;
	}

	for (i = 0; i < (int)pIfList->dwNumberOfItems; i++)
	{
		pIfInfo = (WLAN_INTERFACE_INFO*)&pIfList->InterfaceInfo[i];
		dwResult = WlanGetAvailableNetworkList(m_wlanHandle,
			&pIfInfo->InterfaceGuid,
			0,
			NULL,
			&pBssList);


		if (dwResult != ERROR_SUCCESS)
		{
			// std::cout << "ConnectWiFi WlanRadioError " << std::endl;
			LOG_TRACE(L"ConnectWiFi WlanRadioError");
			return false;
		}
		for (j = 0; j < pBssList->dwNumberOfItems; j++)
		{
			pBssEntry = (WLAN_AVAILABLE_NETWORK*)&pBssList->Network[j];
			char curSSID[36];
			CString curCStringSSID;

			memcpy(curSSID, pBssEntry->dot11Ssid.ucSSID, pBssEntry->dot11Ssid.uSSIDLength);
			curSSID[pBssEntry->dot11Ssid.uSSIDLength] = 0;
			utf8ToUnicode(curCStringSSID, curSSID);
			if (wInfo.cstrSSID.CompareNoCase(curCStringSSID) == 0)
			{
				int status = 0;
				if (!isWlanConnected())// 如果未连接，则连接一次
				{
					//连接WIFi
					WLAN_AVAILABLE_NETWORK wlanAN = pBssList->Network[j];
					WLAN_CONNECTION_PARAMETERS wlanConnPara;
					wlanConnPara.wlanConnectionMode = wlan_connection_mode_profile; //YES,WE CONNECT AP VIA THE PROFILE
					wlanConnPara.strProfile = wlanAN.strProfileName;                // set the profile name
					wlanConnPara.pDot11Ssid = NULL;                                 // SET SSID NULL
					wlanConnPara.dot11BssType = dot11_BSS_type_infrastructure;      //dot11_BSS_type_any,I do not need it this time.       
					wlanConnPara.pDesiredBssidList = NULL;                          // the desired BSSID list is empty
					wlanConnPara.dwFlags = WLAN_CONNECTION_HIDDEN_NETWORK;          //it works on my WIN78
					//WlanConnect是立即返回的，所有返回值没意义，通过注册的回调函数OnNotificationCallback1获取连接结果
					dwResult = WlanConnect(m_wlanHandle, &pIfInfo->InterfaceGuid, &wlanConnPara, NULL);
					// Sleep(1000);
					// 获取连接状态
					result = true;
				}
				else
				{
					LOG_TRACE(L"wlan connected or wlan notify change. can't connect.");
				}
			}
		}
	}
	return result;
}
int GetCPUUsage()
{
	AutoLock al(g_cs);
	//LOG_INFO(_T("GetCPUUsage"));

	if (g_bCPUUsageFirst)
	{
		g_bCPUUsageFirst = false;
		if (CPDHHelper::GetInstance())
		{
			CPDHHelper::GetInstance()->AddMonitorStr(CString(PDH_CPU_INFORMATION_IDLE_MONITOR));
			CPDHHelper::GetInstance()->AsyncStartMonitor(1);
		}
		//Sleep(1100);
	}

	CString strValue;
	double nCurrentCpuRate = 0;

	nCurrentCpuRate = CPDHHelper::GetInstance()->GetCurrentValue();

	nCurrentCpuRate = 100 - nCurrentCpuRate;

	if ((int)nCurrentCpuRate == 100 || (int)nCurrentCpuRate == 0)
	{
		FILETIME idleTime;
		FILETIME kernelTime;
		FILETIME userTime;

		GetSystemTimes(&idleTime, &kernelTime, &userTime);

		int idle = CompareFileTime(&g_CpuTimeInfo.idleTime, &idleTime);
		int ldle = idleTime.dwLowDateTime - g_CpuTimeInfo.idleTime.dwLowDateTime;
		int kernel = CompareFileTime(&g_CpuTimeInfo.kernelTime, &kernelTime);
		int lkernel = kernelTime.dwLowDateTime - g_CpuTimeInfo.kernelTime.dwLowDateTime;
		int user = CompareFileTime(&g_CpuTimeInfo.userTime, &userTime);
		int luser = userTime.dwLowDateTime - g_CpuTimeInfo.userTime.dwLowDateTime;

		if (lkernel + luser == 0)
			return 0;
		//（总的时间-空闲时间）/总的时间=占用cpu的时间就是使用率

		unsigned int total = lkernel + luser;
		unsigned int lusing = lkernel + luser - ldle;

		int iresult = 0;
		if (lusing == total)
		{
			nCurrentCpuRate = 100;
		}
		else
			nCurrentCpuRate = (lusing * 100) / total;

		g_CpuTimeInfo.idleTime = idleTime;
		g_CpuTimeInfo.kernelTime = kernelTime;
		g_CpuTimeInfo.userTime = userTime;
	}
	if (nCurrentCpuRate > 100)
	{
		nCurrentCpuRate = 100;
	}
	return nCurrentCpuRate;
}
#include "CAPSwitch.h"
int scanWiFiCount = 0;
bool CWlanManager::UpdateAvailableWlans()
{
	scanWiFiCount += 1;
	if (scanWiFiCount > 6)
	{
		scanWiFi();
		::Sleep(200);
		scanWiFiCount = 0;
	}
	//scanWiFi();
	return getAvailableWlans();
}
bool CWlanManager::GetBestSignalAP(WINFO& bestInfo, WINFO& lastInfo, std::map<CString, int>&cancelList)
{
	LOG_TRACE(L"update wlan signal.");
	//scanWiFi();
	::Sleep(200);
	UpdateAvailableWlans();
	LOG_TRACE(L"update wlan signal end.");
	int index = 0;
	while (true)
	{
		getBestWlanInfo(bestInfo, index);
		if (cancelList.find(bestInfo.cstrSSID) != cancelList.end())
		{
			index += 1;
		}
		else
		{
			break;
		}
	}
	
	lastInfo = lastWlan;
	if (bestInfo.cstrSSID.Compare(lastInfo.cstrSSID) == 0)
	{
		return false;
	}
	LOG_TRACE(L"get best ap end.");
	return true;
}
bool CWlanManager::scanWiFi()
{
	if (!initialHandle())//初始化Wlanhandle
	{
		std::cout << "initial wlan handle failed" << std::endl;
		return false;
	}

	DWORD dwResult = 0;
	PWLAN_INTERFACE_INFO_LIST pIfList = NULL;
	PWLAN_INTERFACE_INFO pIfInfo = NULL;
	WCHAR GuidString[39] = { 0 };

	PWLAN_AVAILABLE_NETWORK_LIST pBssList = NULL;
	PWLAN_AVAILABLE_NETWORK pBssEntry = NULL;

	unsigned int i = 0;

	//获取Wlan的网卡接口数据
	dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
	if (dwResult != ERROR_SUCCESS)
	{
		return false;
	}

	for (i = 0; i < (int)pIfList->dwNumberOfItems; i++) //遍历每个网卡
	{
		pIfInfo = (WLAN_INTERFACE_INFO*)&pIfList->InterfaceInfo[i];

		dwResult = StringFromGUID2(pIfInfo->InterfaceGuid, (LPOLESTR)&GuidString,
			sizeof(GuidString) / sizeof(*GuidString));

		// 向无线网卡发送探测请求，WlanScan探测会在4秒内陆续更新WIFIList
		dwResult = WlanScan(m_wlanHandle, (const GUID*)(&pIfInfo->InterfaceGuid), NULL, NULL, NULL);
		if (dwResult != ERROR_SUCCESS)
		{
			return false;
		}
	}

	return false;
}

DWORD CWlanManager::GetWlanSpeed(bool isreset)
{
	LOG_TRACE(L"---get wlan speed begin.---");
	if (inGetSpeed)
	{
		LOG_TRACE(L"In speed measurement & break.");
	}
	else
	{
		inGetSpeed = true;
		if (isreset || global_speed == 0)
		{
			auto getWLanSpeedThread = [&]()
			{
				LOG_TRACE(L"get wlan speed thread begin.");
				//TSTRING tme1 = GetTime();
				Sleep(60000);// 静默1分钟
				//TSTRING tme2 = GetTime();
				//LOG_TRACE(L"report login threads.");
				while (true)
				{
					if (GetCPUUsage() < 30)
					{
						LOG_INFO(L"$117$ cpu less then 30, start wlan speed.");
						LOG_TRACE(L"CPU 使用率小于30，开始测速.");
						break;
					}
					else
					{
						LOG_INFO(L"$118$ 10min check cpu using.");
						LOG_TRACE(L"10分钟以后继续探测CPU使用率");
						Sleep(60000);
					}
				}
				CAPSwitch::GetInstance().GetBandwidth(global_speed);
				LOG_INFO(L"$129$ get wlan speed success, speed = %d", global_speed);
				if (global_speed > 1024 * 1024)
				{
					//if (global_speed < 1024 * 1024 * 30)
					//{
					// 
					//}//
					// 保存数据到注册表
					Json::Value root;
					root["level1"] = (int)(global_speed * 0.50);
					root["level2"] = (int)(global_speed * 0.30);
					root["level3"] = (int)(global_speed * 0.20);
					CString szSpeedJson;
					Json::FastWriter writer;
					string jsontraffic = writer.write(root);
					szSpeedJson = CommonHelper::ConvertUtf8ToLocal(jsontraffic);
					if (CRegHelper::SetRegistryValue(HKEY_CURRENT_USER, L"Software\\Lenovo\\SmartEngine\\Configs", L"trafficJson", szSpeedJson, TRUE))
					{
						LOG_INFO(L"$129$ save wlan speed success");
					}
				}
				else
				{
					LOG_INFO(L"$129$ delete wlan speed success");
					CRegHelper::DeleteRegistryKey(HKEY_CURRENT_USER, L"Software\\Lenovo\\SmartEngine\\Configs", L"trafficJson", TRUE);
				}
				inGetSpeed = false;
			};
			thread reportThread(getWLanSpeedThread);
			reportThread.detach();

		}
	}
	LOG_TRACE(L"---get wlan speed end.---");
	return global_speed;
}