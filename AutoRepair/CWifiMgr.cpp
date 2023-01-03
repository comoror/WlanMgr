#include <Windows.h>
#include <wlanapi.h>
#include <algorithm>
#include <thread>
#include <netlistmgr.h>
#include <string>

#include "defines.h"
#include "CWifiMgr.h"

#pragma comment(lib, "Wlanapi.lib")

CWifiMgr::CWifiMgr()
{
	LOG_TRACE("CWifiMgr");

	m_bRadioState = false;
	m_bIsConnected = false;
	memset(m_szLastConnSSID, 0, sizeof(m_szLastConnSSID));
	memset(m_szLastDisConnSSID, 0, sizeof(m_szLastConnSSID));

	DWORD dwRes = 0;
	DWORD dwClientVersion = 2;   //2：Client version for Windows Vista and Windows Server 2008
	DWORD dwCurVersion = 0;
	if ((dwRes = WlanOpenHandle(dwClientVersion, NULL, &dwCurVersion, &m_wlanHandle)) != ERROR_SUCCESS)
	{
		LOG_TRACE("WlanOpenHandle() fail: %d\n", dwRes);
		m_wlanHandle = NULL;
	}
	else
	{
		LOG_TRACE("WlanOpenHandle() ok.");
	}

	//1、获取当前无线开关状态
	checkWifiRadioState();

	//2、获取当前连接状态
	checkWifiNetworkWork();

	RefreshAvailableWifi();
	Reconnect(true);
}

CWifiMgr::~CWifiMgr()
{
	LOG_TRACE("~CWifiMgr");

	m_vecCanConnectWifi.clear();

	if (m_wlanHandle != NULL)
	{
		WlanCloseHandle(m_wlanHandle, NULL);
		m_wlanHandle = NULL;
	}
}

DWORD CWifiMgr::RegisteCallback(WLAN_NOTIFICATION_CALLBACK callbackfunc, bool isRegister)
{
	if (m_wlanHandle == NULL)
	{
		LOG_TRACE("Invalid Wlan Hanle.\n");
		return -1;
	}

	DWORD dwRes = 0;

	if (isRegister)
	{
		// 注册消息通知回调
		if ((dwRes = WlanRegisterNotification(m_wlanHandle,
			WLAN_NOTIFICATION_SOURCE_ALL, TRUE,
			WLAN_NOTIFICATION_CALLBACK(callbackfunc),
			NULL, nullptr, nullptr)) != ERROR_SUCCESS)
		{
			LOG_TRACE("WlanRegisterNotification() register fail %d\n", dwRes);
		}
		else
		{
			LOG_TRACE("WlanRegisterNotification() register ok.\n");
		}
	}
	else
	{
		if ((dwRes = WlanRegisterNotification(m_wlanHandle,
			WLAN_NOTIFICATION_SOURCE_NONE, TRUE,
			NULL,
			NULL, nullptr, nullptr)) != ERROR_SUCCESS)// dispose wlan callback
		{
			LOG_TRACE("WlanRegisterNotification() unregister fail %d.\n", dwRes);
		}
		else
		{
			LOG_TRACE("WlanRegisterNotification() unregister ok.\n");
		}
	}
	return dwRes;
}

bool compareFuncWifi(WifiInfo info1, WifiInfo info2)
{
	if (info1.ulSignalStrength == info2.ulSignalStrength)
	{
		if (strcmp(info1.szSSID, info2.szSSID) == 0)
		{
			return wcslen(info1.wszProfileName) > wcslen(info2.wszProfileName);
		}
		else
		{
			return (strstr(info1.szSSID, "5G") != NULL) ? true : false;
		}
	}
	return info1.ulSignalStrength > info2.ulSignalStrength;
}

SIZE_T CWifiMgr::RefreshAvailableWifi()
{
	if (m_wlanHandle == NULL)
	{
		LOG_TRACE("Invalid Wlan Hanle.\n");
		return -1;
	}

	DWORD dwResult = 0;
	PWLAN_INTERFACE_INFO_LIST pIfList = NULL;

	dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
	if (dwResult != ERROR_SUCCESS)
	{
		LOG_TRACE("WlanEnumInterfaces() fail: %d\n", dwResult);
		return dwResult;
	}

	m_vecCanConnectWifi.clear();

	if (pIfList->dwNumberOfItems == 0)// 网卡数为0
	{
		LOG_TRACE("no Wlan Device found");
	}
	else
	{
		PWLAN_AVAILABLE_NETWORK_LIST pBssList = NULL;
		PWLAN_AVAILABLE_NETWORK pBssEntry = NULL;

		for (DWORD i = 0; i < pIfList->dwNumberOfItems; i++)
		{
			PWLAN_INTERFACE_INFO pIfInfo = (WLAN_INTERFACE_INFO*)&pIfList->InterfaceInfo[i];
			dwResult = WlanGetAvailableNetworkList(m_wlanHandle, 
				&pIfInfo->InterfaceGuid, 
				WLAN_AVAILABLE_NETWORK_INCLUDE_ALL_MANUAL_HIDDEN_PROFILES, 
				NULL, 
				&pBssList);

			if (dwResult != ERROR_SUCCESS)
			{
				LOG_TRACE("WlanGetAvailableNetworkList() fail: %d\n", dwResult);
				continue;
			}

			if (!m_bIsConnected && (pIfInfo->isState == wlan_interface_state_connected))
			{
				m_bIsConnected = true;
			}

			LOG_TRACE("Interface: %d", i);

			for (DWORD j = 0; j < pBssList->dwNumberOfItems; j++)
			{
				pBssEntry = (WLAN_AVAILABLE_NETWORK*)&pBssList->Network[j];

				//获取SSID
				char ucSSID[DOT11_SSID_MAX_LENGTH] = { 0 };
				memcpy(ucSSID, pBssEntry->dot11Ssid.ucSSID, pBssEntry->dot11Ssid.uSSIDLength);
				//utf8ToUnicode(info.cstrSSID, ssid);

				LOG_TRACE("\tNetwork: %d\n", j);
				LOG_TRACE("\tLength:%u, SSID: %s\n", pBssEntry->dot11Ssid.uSSIDLength, ucSSID);
				LOG_TRACE("\twlanSignalQuality: %d\n", pBssEntry->wlanSignalQuality);
				LOG_TRACE("\tConnected: %s\n", (pBssEntry->dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED)?"True":"False");
				LOG_TRACE("\tHas Profile: %s\n", (pBssEntry->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE)?"True":"False");
				LOG_TRACE("\tConnectable: %s\n", (pBssEntry->bNetworkConnectable)?"True":"False");
				LOG_TRACE("\tSecurityEnabled: %s\n", (pBssEntry->bSecurityEnabled)?"True":"False");

				if (pBssEntry->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE)
				{
					WifiInfo info = { 0 };

					info.indexIf = i;
					info.guidIf = pIfInfo->InterfaceGuid;

					wcscpy_s(info.wszProfileName, pBssEntry->strProfileName);
					strcpy_s(info.szSSID, ucSSID);
					info.ulSignalStrength = pBssEntry->wlanSignalQuality;
					info.bIsConnected = (pBssEntry->dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) ? TRUE : FALSE;
					//info.bEverConnected = (pBssEntry->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE) ? TRUE : FALSE;

					if (info.bIsConnected)
					{
						strcpy_s(m_szLastConnSSID, ucSSID);
					}

					PWCHAR pXmlContent = NULL;
					if (ERROR_SUCCESS != (dwResult = WlanGetProfile(m_wlanHandle,
						&pIfInfo->InterfaceGuid, pBssEntry->strProfileName, NULL, &pXmlContent, NULL, NULL)))
					{
						LOG_TRACE("WlanGetProfile() failed: %d", dwResult);
						info.bAutoConnect = FALSE;
					}
					else
					{
						std::wstring cstrXml(pXmlContent);
						
						size_t n = cstrXml.find(L"<connectionMode>manual</connectionMode>");
						info.bAutoConnect = (n != std::wstring::npos) ? FALSE : TRUE;

						WlanFreeMemory(pXmlContent);
						pXmlContent = NULL;
					}

					if (!m_bHasAutoWifi && info.bAutoConnect)
					{
						m_bHasAutoWifi = true;
					}

					m_vecCanConnectWifi.push_back(info);
				}
			}

			WlanFreeMemory(pBssList);
			pBssList = NULL;
		}
	}

	WlanFreeMemory(pIfList);
	pIfList = NULL;

	std::sort(m_vecCanConnectWifi.begin(), m_vecCanConnectWifi.end(), compareFuncWifi);

	DWORD count = 0;
	for (const WifiInfo& info : m_vecCanConnectWifi)	
	{
		LOG_TRACE("\tNetwork: %d", count++);
		LOG_TRACE("\tSSID: %s", info.szSSID);
		LOG_TRACE("\twlanSignalQuality: %d", info.ulSignalStrength);
	}

	return m_vecCanConnectWifi.size();
}

VOID CWifiMgr::UpdateWifiProfiles()
{
	auto updateProfileThread = [&]()
	{
		DWORD dwResult = 0;

		PWLAN_INTERFACE_INFO_LIST pInterfaceList = NULL;
		if (ERROR_SUCCESS != (dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pInterfaceList)))
		{
			LOG_TRACE("WlanEnumInterfaces() failed: %d", dwResult);
			return;
		}

		for (DWORD i = 0; i < pInterfaceList->dwNumberOfItems; i++)
		{
			GUID guidIf = pInterfaceList->InterfaceInfo[i].InterfaceGuid;

			PWLAN_PROFILE_INFO_LIST pProfileList = NULL;
			if (ERROR_SUCCESS != (dwResult = WlanGetProfileList(m_wlanHandle, 
				&guidIf, NULL, &pProfileList)))
			{
				LOG_TRACE("WlanGetProfileList() failed: %d", dwResult);
				continue;
			}

			for (DWORD j = 0; j < pProfileList->dwNumberOfItems; j++)
			{
				PWLAN_PROFILE_INFO pProfile = (PWLAN_PROFILE_INFO)&pProfileList->ProfileInfo[j];
				PWCHAR pXmlContent = NULL;
				if (ERROR_SUCCESS != (dwResult = WlanGetProfile(m_wlanHandle,
					&guidIf, pProfile->strProfileName, NULL, &pXmlContent, NULL, NULL)))
				{
					LOG_TRACE("WlanGetProfile() failed: %d", dwResult);
					continue;
				}
				printf("%ws\n", pProfile->strProfileName);
				printf("%ws\n", pXmlContent);

				WlanFreeMemory(pXmlContent);
				pXmlContent = NULL;
			}

			WlanFreeMemory(pProfileList);
			pProfileList = NULL;
		}

		WlanFreeMemory(pInterfaceList);
		pInterfaceList = NULL;
	};

	std::thread t(updateProfileThread);
	t.detach();
}

DWORD CWifiMgr::connectWifi(WifiInfo info)
{
	WLAN_CONNECTION_PARAMETERS wlanConnPara;
	wlanConnPara.wlanConnectionMode = wlan_connection_mode_profile; //YES,WE CONNECT AP VIA THE PROFILE
	wlanConnPara.strProfile = info.wszProfileName;                // set the profile name
	wlanConnPara.pDot11Ssid = NULL;                                 // SET SSID NULL
	wlanConnPara.dot11BssType = dot11_BSS_type_infrastructure;      //dot11_BSS_type_any,I do not need it this time.       
	wlanConnPara.pDesiredBssidList = NULL;                          // the desired BSSID list is empty
	wlanConnPara.dwFlags = WLAN_CONNECTION_HIDDEN_NETWORK;          //it works on my WIN78

	DWORD dwRes = 0;
	if (ERROR_SUCCESS != (dwRes = WlanConnect(m_wlanHandle, &info.guidIf, &wlanConnPara, NULL)))
	{
		LOG_TRACE("WlanConnect() failed: %d", dwRes);
	}
	else
	{
		LOG_TRACE("WlanConnect() ok: %s", info.szSSID);
	}

	return dwRes;
}

DWORD CWifiMgr::disConnectWifi()
{
	DWORD dwResult = 0;

	PWLAN_INTERFACE_INFO_LIST pInterfaceList = NULL;
	if (ERROR_SUCCESS != (dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pInterfaceList)))
	{
		LOG_TRACE("WlanEnumInterfaces() failed: %d", dwResult);
		return dwResult;
	}

	for (DWORD i = 0; i < pInterfaceList->dwNumberOfItems; i++)
	{
		PWLAN_INTERFACE_INFO pIfInfo = (WLAN_INTERFACE_INFO*)&pInterfaceList->InterfaceInfo[i];

		if (ERROR_SUCCESS != (dwResult = WlanDisconnect(m_wlanHandle, &pIfInfo->InterfaceGuid, NULL)))
		{
			LOG_TRACE("WlanDisconnect() failed: %d", dwResult);
		}
		else
		{
			LOG_TRACE("WlanDisconnect() ok");
		}
	}

	return 0;
}

bool CWifiMgr::Reconnect(bool bConnectLastWifi)
{
	LOG_TRACE("=====重连====");

	auto threadReconnect = [=]() {

		if (m_bIsConnected)
		{
			LOG_TRACE("has connected wifi, no need to manual connect");
			return;
		}

		if (m_bHasAutoWifi)
		{
			LOG_TRACE("has auto connect wifi, no need to manual connect");
			return;
		}

		LOG_TRACE("m_szLastConnSSID: %s", m_szLastConnSSID);
		LOG_TRACE("m_szLastDisConnSSID: %s", m_szLastDisConnSSID);

		if (bConnectLastWifi)
		{
			for (const auto& info : m_vecCanConnectWifi)
			{
				if (strcmp(info.szSSID, m_szLastConnSSID) == 0)
				{
					if (!connectWifi(info))
					{
						LOG_TRACE("=====重连成功====");
						return;
					}
					break;
				}
			}
		}

		for (const auto& info : m_vecCanConnectWifi)
		{
			if (!bConnectLastWifi && (strcmp(info.szSSID, m_szLastConnSSID) == 0))
			{
				continue;
			}

			if (!connectWifi(info))
			{
				LOG_TRACE("=====重连成功====");
				return;
			}
		}
		LOG_TRACE("=====重连失败====");
	};

	std::thread t(threadReconnect);
	t.detach();

	return false;
}

bool CWifiMgr::IsConnectedOK()
{
	SYSTEMTIME ct;
	GetSystemTime(&ct);
	LOG_TRACE("[%02d:%02d:%02d.%03d]", ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds);

	m_bIsConnected = false;
	int count = 0;
	while (1)
	{
		checkWifiNetworkWork();
		if (m_bIsConnected)
		{
			LOG_TRACE("====连接正常====");
			break;
		}
		else
		{
			LOG_TRACE("====连接异常====");
		}

		Sleep(1000);
		count++;
		if (count > 3)
			break;
	}

	return m_bIsConnected;
}

VOID CWifiMgr::SetRadioState(bool bIsOn)
{
	m_bRadioState = bIsOn;
}

bool CWifiMgr::GetRadioState()
{
	return m_bRadioState;
}

VOID CWifiMgr::SetLastConnected(DOT11_SSID ssid)
{
	memset(m_szLastConnSSID, 0, DOT11_SSID_MAX_LENGTH);
	memcpy(m_szLastConnSSID, ssid.ucSSID, ssid.uSSIDLength);
}

VOID CWifiMgr::SetLastDisConnected(DOT11_SSID ssid)
{
	memset(m_szLastDisConnSSID, 0, DOT11_SSID_MAX_LENGTH);
	memcpy(m_szLastDisConnSSID, ssid.ucSSID, ssid.uSSIDLength);
}

VOID CWifiMgr::checkWifiRadioState()
{
	DWORD dwResult = 0;

	PWLAN_INTERFACE_INFO_LIST pIfList = NULL;
	do
	{
		dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
		if (dwResult != ERROR_SUCCESS)
		{
			LOG_TRACE("WlanEnumInterfaces() fail: %d\n", dwResult);
			break;
		}

		if (pIfList->dwNumberOfItems == 0)// 网卡数为0
		{
			LOG_TRACE("no Wlan Device found");
			break;
		}

		for (DWORD i = 0; i < pIfList->dwNumberOfItems; i++)
		{
			PVOID pData = NULL;
			DWORD dwDataSize = 0;
			PWLAN_INTERFACE_INFO pIfInfo = (WLAN_INTERFACE_INFO*)&pIfList->InterfaceInfo[i];
			if (ERROR_SUCCESS != (dwResult = WlanQueryInterface(m_wlanHandle,
				&pIfInfo->InterfaceGuid,
				wlan_intf_opcode_radio_state,
				NULL,
				&dwDataSize,
				&pData,
				NULL)))
			{
				LOG_TRACE("WlanQueryInterface() fail %d\n", dwResult);
				continue;
			}

			PWLAN_RADIO_STATE pRadioState = (PWLAN_RADIO_STATE)pData;

			if (pRadioState->PhyRadioState[0].dot11SoftwareRadioState == dot11_radio_state_on)
			{
				m_bRadioState = true;
			}
			//else
			//{
			//	m_bRadioState = false;
			//}

			WlanFreeMemory(pData);
			pData = NULL;
		}

	} while (FALSE);

	if (pIfList)
	{
		WlanFreeMemory(pIfList);
		pIfList = NULL;
	}
}

VOID CWifiMgr::checkWifiNetworkWork()
{
	auto threadCheck = [&]() {

		CoInitialize(NULL);

		IUnknown* pUnknown = NULL;
		HRESULT Result = CoCreateInstance(CLSID_NetworkListManager, NULL, CLSCTX_ALL, IID_IUnknown, (void**)&pUnknown);
		if (SUCCEEDED(Result))
		{
			INetworkListManager* pNetworkListManager = NULL;
			if (pUnknown)
				Result = pUnknown->QueryInterface(IID_INetworkListManager, (void**)&pNetworkListManager);
			if (SUCCEEDED(Result))
			{
				VARIANT_BOOL IsConnect = VARIANT_FALSE;
				if (pNetworkListManager)
					Result = pNetworkListManager->get_IsConnected(&IsConnect);
				if (SUCCEEDED(Result))
				{
					m_bIsConnected = (IsConnect == VARIANT_TRUE) ? true : false;
				}
			}
			if (pNetworkListManager)
				pNetworkListManager->Release();
		}
		if (pUnknown)
			pUnknown->Release();
		CoUninitialize();

	};

	std::thread t(threadCheck);
	t.detach();
}

DWORD CWifiMgr::Rescan()
{
	if (m_wlanHandle == NULL)
	{
		LOG_TRACE("Invalid Wlan Hanle.\n");
		return -1;
	}

	DWORD dwResult = 0;
	PWLAN_INTERFACE_INFO_LIST pIfList = NULL;

	//获取Wlan的网卡接口数据
	dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
	if (dwResult != ERROR_SUCCESS)
	{
		return dwResult;
	}

	if (pIfList->dwNumberOfItems == 0)// 网卡数为0
	{
		LOG_TRACE("no Wlan Device found");
		WlanFreeMemory(pIfList);
		pIfList = NULL;

		return -2;
	}

	for (DWORD i = 0; i < pIfList->dwNumberOfItems; i++) //遍历每个网卡
	{
		PWLAN_INTERFACE_INFO pIfInfo = (WLAN_INTERFACE_INFO*)&pIfList->InterfaceInfo[i];

		// 向无线网卡发送探测请求，WlanScan探测会在4秒内陆续更新WIFIList
		dwResult = WlanScan(m_wlanHandle, (const GUID*)(&pIfInfo->InterfaceGuid), NULL, NULL, NULL);
		if (dwResult != ERROR_SUCCESS)
		{
			LOG_TRACE("WlanScan() failed %d: %d", i, dwResult);
		}
		else
		{
			LOG_TRACE("WlanScan() ok %d", i);
		}
	}
	WlanFreeMemory(pIfList);
	pIfList = NULL;

	m_bHasAutoWifi = false;
	m_bIsConnected = false;

	return 0;
}