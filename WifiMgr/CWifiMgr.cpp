#include "pch.h"
#include <algorithm>
#include <stdlib.h>
#include <sstream>
#include <iomanip>
#include <netlistmgr.h>
#include "Util_NetMgr.h"
#include "CWifiMgr.h"

#pragma comment(lib, "Wlanapi.lib")

CWifiMgr::CWifiMgr():
	m_bRadioState(TRUE),
	m_bWlanSvcState(TRUE),
	m_bHasAutoWifi(FALSE),
	m_bIsConnected(FALSE),
	m_guidCurrentInf(GUID_NULL),
	m_guidCurrentConn(GUID_NULL),
	m_dwConnectivity(0),
	m_iConnectState(0),
	m_dwCurrentScore(0)
{
	DBG_TRACE("CWifiMgr");

	OpenWlanHandle();
}

CWifiMgr::~CWifiMgr()
{
	DBG_TRACE("~CWifiMgr");

	m_vecAvailableWifi.clear();
	m_vecProfiles.clear();
	m_mapChannels.clear();

	if (m_wlanHandle != NULL)
	{
		WlanCloseHandle(m_wlanHandle, NULL);
		m_wlanHandle = NULL;
	}
}

DWORD CWifiMgr::OpenWlanHandle()
{
	DWORD dwResult = 0;
	if (m_wlanHandle != NULL)
	{
		WlanCloseHandle(m_wlanHandle, NULL);
		m_wlanHandle = NULL;
	}

	DWORD dwClientVersion = 2;   //2£ºClient version for Windows Vista and Windows Server 2008
	DWORD dwCurVersion = 0;
	if ((dwResult = WlanOpenHandle(dwClientVersion, NULL, &dwCurVersion, &m_wlanHandle)) != ERROR_SUCCESS)
	{
		DBG_ERROR("WlanOpenHandle() fail: %d", dwResult);
		m_wlanHandle = NULL;
	}
	else
	{
		DBG_INFO("WlanOpenHandle() ok.");
	}

	return dwResult;
}

DWORD CWifiMgr::CheckWlanSvc()
{
	DWORD dwResult = 0;
	PWLAN_INTERFACE_INFO_LIST pIfList = NULL;

	dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
	if (dwResult != ERROR_SUCCESS)
	{
		DBG_ERROR("WlanEnumInterfaces() fail: %d", dwResult);
	}

	if (pIfList)
	{
		WlanFreeMemory(pIfList);
		pIfList = NULL;
	}

	m_bWlanSvcState = (dwResult == ERROR_SUCCESS) ? TRUE : FALSE;
	return dwResult;
}

VOID CWifiMgr::Reset()
{
	DBG_TRACE("Reset");

	m_bRadioState = TRUE;
	m_bHasAutoWifi = FALSE;
	//m_bIsConnected = FALSE;
	//m_guidCurrentInf = GUID_NULL;
	m_guidCurrentConn = GUID_NULL;
	m_dwConnectivity = 0;
	m_iConnectState = 0;

	m_vecAvailableWifi.clear();
	m_vecProfiles.clear();
	m_mapChannels.clear();

	//Rescan();   //init wifi list
}

DWORD CWifiMgr::RegisteCallback(WLAN_NOTIFICATION_CALLBACK callbackfunc, bool isRegister, PVOID pContext)
{
	if (m_wlanHandle == NULL)
	{
		DBG_ERROR("Invalid Wlan Hanle.");
		return -1;
	}

	DWORD dwRes = 0;

	if (isRegister)
	{
		if ((dwRes = WlanRegisterNotification(m_wlanHandle,
			WLAN_NOTIFICATION_SOURCE_ALL, TRUE,
			WLAN_NOTIFICATION_CALLBACK(callbackfunc),
			pContext, nullptr, nullptr)) != ERROR_SUCCESS)
		{
			DBG_ERROR("WlanRegisterNotification() register fail %d", dwRes);
		}
		else
		{
			DBG_INFO("WlanRegisterNotification() register ok.");
		}
	}
	else
	{
		if ((dwRes = WlanRegisterNotification(m_wlanHandle,
			WLAN_NOTIFICATION_SOURCE_NONE, TRUE,
			NULL,
			NULL, nullptr, nullptr)) != ERROR_SUCCESS)// dispose wlan callback
		{
			DBG_ERROR("WlanRegisterNotification() unregister fail %d.", dwRes);
		}
		else
		{
			DBG_INFO("WlanRegisterNotification() unregister ok.");
		}
	}
	return dwRes;
}

bool compareFuncWifi(WifiInfo& info1, WifiInfo& info2)
{
	return info1.dwScore > info2.dwScore;
}

bool compareFuncChannel(WifiChannel& ch1, WifiChannel& ch2)
{
	return ch1.wlanBssEntry.uLinkQuality > ch2.wlanBssEntry.uLinkQuality;
}

std::vector<WifiInfo> CWifiMgr::GetAvailableWiFi()
{
	std::lock_guard<std::mutex> guard(m_mtxVec);

	return m_vecAvailableWifi;
}

VOID DumpWlanNetworkInfo(DWORD index, PWLAN_AVAILABLE_NETWORK pNetwork)
{
	std::string utf8ssid = util_string::get_utf8ssid(pNetwork->dot11Ssid);

	DBG_TRACE("Network: %d", index);
	DBG_TRACE("\tLength:%u, SSID: %ws", pNetwork->dot11Ssid.uSSIDLength, util_string::utf8string2wstring(utf8ssid).c_str());
	DBG_TRACE("\tuNumberOfBssids: %d", pNetwork->uNumberOfBssids);
	DBG_TRACE("\twlanSignalQuality: %d", pNetwork->wlanSignalQuality);
	DBG_TRACE("\tFlags: 0x%08X", pNetwork->dwFlags);
	DBG_TRACE("\tCONNECTED: %hs", (pNetwork->dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) ? "True" : "False");
	DBG_TRACE("\tHAS_PROFILE: %hs", (pNetwork->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE) ? "True" : "False");
	DBG_TRACE("\tAUTO_CONNECT_FAILED: %hs", (pNetwork->dwFlags & WLAN_AVAILABLE_NETWORK_AUTO_CONNECT_FAILED) ? "True" : "False");
	DBG_TRACE("\tSecurityEnabled: %hs", (pNetwork->bSecurityEnabled) ? "True" : "False");
	DBG_TRACE("\tNetworkConnectable: %hs", (pNetwork->bNetworkConnectable) ? "True" : "False");
	DBG_TRACE("\tdot11DefaultAuthAlgorithm: %d", pNetwork->dot11DefaultAuthAlgorithm);
	DBG_TRACE("\tdot11DefaultCipherAlgorithm: %d", pNetwork->dot11DefaultCipherAlgorithm);
	DBG_TRACE("\tdot11BssType: %d", pNetwork->dot11BssType);
	if (!pNetwork->bNetworkConnectable)
	{
		WCHAR bufReason[MAX_PATH] = { 0 };
		if (ERROR_SUCCESS == WlanReasonCodeToString(pNetwork->wlanNotConnectableReason, MAX_PATH, bufReason, NULL))
		{
			DBG_TRACE("wlanNotConnectableReason(%d): %ws", pNetwork->wlanNotConnectableReason, bufReason);
		}
		else
		{
			DBG_TRACE("wlanNotConnectableReason: %d", pNetwork->wlanNotConnectableReason);
		}
	}

	CHAR szProtos[64] = { 0 };
	strcpy_s(szProtos, "WiFi ");
	for (DWORD n = 0; n < pNetwork->uNumberOfPhyTypes; n++)
	{
		if (n > 0)
		{
			strcat_s(szProtos, "/");
		}
		switch (pNetwork->dot11PhyTypes[n])
		{
		case dot11_phy_type_ofdm:	// = 4,   // 11a
			strcat_s(szProtos, "2");
			break;
		case dot11_phy_type_hrdsss:	// = 5,   // 11b
			strcat_s(szProtos, "1");
			break;
		case dot11_phy_type_erp:	// = 6,   // 11g
			strcat_s(szProtos, "3");
			break;
		case dot11_phy_type_ht:		// = 7,   // 11n
			strcat_s(szProtos, "4");
			break;
		case dot11_phy_type_vht:	// = 8,   // 11ac
			strcat_s(szProtos, "5");
			break;
		case dot11_phy_type_he:		// = 10,  // 11ax
			strcat_s(szProtos, "6");
			break;
		default:
			strcat_s(szProtos, "?");
			break;
		}
		DBG_TRACE("\tdot11PhyTypes:%d", pNetwork->dot11PhyTypes[n]);
	}
}

SIZE_T CWifiMgr::UpdateAvailableWifi()
{
	DWORD dwResult = 0;
	PWLAN_INTERFACE_INFO_LIST pIfList = NULL;

	std::lock_guard<std::mutex> guard(m_mtxVec);

	m_bHasAutoWifi = FALSE;
	m_bIsConnected = FALSE;
	m_guidCurrentInf = GUID_NULL;

	m_vecAvailableWifi.clear();
	m_vecProfiles.clear();
	m_mapChannels.clear();

	dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
	if (dwResult != ERROR_SUCCESS)
	{
		DBG_ERROR("WlanEnumInterfaces() fail: %d", dwResult);
		return 0;
	}

	if (pIfList->dwNumberOfItems == 0)// Íø¿¨ÊýÎª0
	{
		DBG_INFO("no Wlan Device found");
	}
	else
	{
		DWORD index = 0;
		std::vector<WifiInfo> vecWifis;

		for (DWORD i = 0; i < pIfList->dwNumberOfItems; i++)
		{
			PWLAN_INTERFACE_INFO pIfInfo = (WLAN_INTERFACE_INFO*)&pIfList->InterfaceInfo[i];

			DBG_TRACE("Interface: %d", i);
			DBG_TRACE("Interface: %hs", util_string::guid_to_string(pIfInfo->InterfaceGuid).c_str());
			m_guidCurrentInf = pIfInfo->InterfaceGuid;

			// variables used for WlanQueryInterfaces for opcode = wlan_intf_opcode_current_connection
			PWLAN_CONNECTION_ATTRIBUTES pConnectInfo = NULL;

			// If interface state is connected, call WlanQueryInterface
			// to get current connection attributes
			if (pIfInfo->isState == wlan_interface_state_connected)
			{
				m_bIsConnected = TRUE;
				pConnectInfo = getConnectionAttr();
			}
			else
			{
				m_bIsConnected = FALSE;
			}
			UpdateConnectivity();

			PWLAN_PROFILE_INFO_LIST pProfileList = NULL;
			dwResult = WlanGetProfileList(m_wlanHandle,
				&pIfInfo->InterfaceGuid,
				NULL,
				&pProfileList);
			if (dwResult == ERROR_SUCCESS)
			{
				for (DWORD j = 0; j < pProfileList->dwNumberOfItems; j++)
				{
					WifiProfile profile = { 0 };
					profile.indexIf = i;
					wcscpy_s(profile.wszProfileName, pProfileList->ProfileInfo[j].strProfileName);

					m_vecProfiles.push_back(profile);
				}
			}
			if (pProfileList)
			{
				WlanFreeMemory(pProfileList);
				pProfileList = NULL;
			}

			PWLAN_AVAILABLE_NETWORK_LIST pNetworkList = NULL;
			dwResult = WlanGetAvailableNetworkList(m_wlanHandle,
				&pIfInfo->InterfaceGuid,
				WLAN_AVAILABLE_NETWORK_INCLUDE_ALL_MANUAL_HIDDEN_PROFILES,
				NULL,
				&pNetworkList);

			if (dwResult != ERROR_SUCCESS)
			{
				DBG_ERROR("WlanGetAvailableNetworkList() fail: %d", dwResult);
				continue;
			}

			for (DWORD j = 0; j < pNetworkList->dwNumberOfItems; j++)
			{
				PWLAN_AVAILABLE_NETWORK pNetwork = &pNetworkList->Network[j];

				DumpWlanNetworkInfo(j, pNetwork);

				if (!pNetwork->bNetworkConnectable)
				{
					DBG_TRACE("NetworkConnectable is FALSE, pass");
					continue;
				}

				WifiInfo info = { 0 };

				std::string utf8ssid = util_string::get_utf8ssid(pNetwork->dot11Ssid);

				info.indexIf = i;
				info.guidIf = pIfInfo->InterfaceGuid;
				info.utf8ssid = utf8ssid;
				info.ulSignalQuality = pNetwork->wlanSignalQuality;
				memcpy(&info.wlanNetwork, pNetwork, sizeof(WLAN_AVAILABLE_NETWORK));

				//wcscpy_s(info.wszProfileName, pNetwork->strProfileName);
				//strcpy_s(info.szSSID, ucSSID);

				info.nProtos = pNetwork->uNumberOfPhyTypes;
				for (DWORD n = 0; n < pNetwork->uNumberOfPhyTypes; n++)
				{
					switch (pNetwork->dot11PhyTypes[n])
					{
					case dot11_phy_type_ofdm:	// = 4,   // 11a
						info.nGeneration = max(info.nGeneration, 2);
						info.dwProtoFlags |= FLAG_WIFI_2;
						break;
					case dot11_phy_type_hrdsss:	// = 5,   // 11b
						info.nGeneration = max(info.nGeneration, 1);
						info.dwProtoFlags |= FLAG_WIFI_1;
						break;
					case dot11_phy_type_erp:	// = 6,   // 11g
						info.nGeneration = max(info.nGeneration, 3);
						info.dwProtoFlags |= FLAG_WIFI_3;
						break;
					case dot11_phy_type_ht:		// = 7,   // 11n
						info.nGeneration = max(info.nGeneration, 4);
						info.dwProtoFlags |= FLAG_WIFI_4;
						break;
					case dot11_phy_type_vht:	// = 8,   // 11ac
						info.nGeneration = max(info.nGeneration, 5);
						info.dwProtoFlags |= FLAG_WIFI_5;
						break;
					case dot11_phy_type_he:		// = 10,  // 11ax
						info.nGeneration = max(info.nGeneration, 6);
						info.dwProtoFlags |= FLAG_WIFI_6;
						break;
					default:
						info.dwProtoFlags |= FLAG_WIFI_0;
						break;
					}
				}

				info.bIsConnected = (pNetwork->dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) ? TRUE : FALSE;
				info.bHasProfile = (pNetwork->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE) ? TRUE : FALSE;

				if (info.bIsConnected)
				{
					m_strLastConnSSID = info.utf8ssid;

					if (pConnectInfo)
					{
						info.ulTxRateMbps = pConnectInfo->wlanAssociationAttributes.ulTxRate / 1000;
						info.ulRxRateMbps = pConnectInfo->wlanAssociationAttributes.ulRxRate / 1000;
					}
					else
					{
						ASSERT(FALSE);
					}
				}

				if(info.bHasProfile)
				{
					info.iAutoConnect = getConnectType(pNetwork->strProfileName);

					if (!m_bHasAutoWifi && (info.iAutoConnect == 2))
					{
						m_bHasAutoWifi = true;
					}
				}

				getNetworkChannels(pIfInfo->InterfaceGuid, pNetwork, pConnectInfo, index, &info);
				if (info.nChannels == 0)
				{
					DBG_ERROR("empty bss list");
				}

				info.index = index;
				info.dwScore = getScore(info);

				for (WifiInfo& wifi : vecWifis)
				{
					if (wifi.utf8ssid == utf8ssid)
					{
						DBG_TRACE("Already Exist: %ws.", util_string::utf8string2wstring(utf8ssid).c_str());

						if (memcmp(&wifi.wlanNetwork, pNetwork, sizeof(WLAN_AVAILABLE_NETWORK)) == 0)
						{
							ASSERT(FALSE);
						}
						else
						{
							//ASSERT(wcscmp(wifi.wlanNetwork.strProfileName, info.wlanNetwork.strProfileName) == 0);	//DBG_INFO("strProfileName");
							ASSERT(memcmp(&wifi.wlanNetwork.dot11Ssid, &info.wlanNetwork.dot11Ssid, sizeof(DOT11_SSID)) == 0);//DBG_INFO("dot11Ssid");
							ASSERT(wifi.wlanNetwork.dot11BssType == info.wlanNetwork.dot11BssType);//DBG_INFO("dot11BssType");
							ASSERT(wifi.wlanNetwork.uNumberOfBssids == info.wlanNetwork.uNumberOfBssids);//DBG_INFO("uNumberOfBssids");
							ASSERT(wifi.wlanNetwork.bNetworkConnectable == info.wlanNetwork.bNetworkConnectable);//DBG_INFO("bNetworkConnectable");
							ASSERT(wifi.wlanNetwork.wlanNotConnectableReason == info.wlanNetwork.wlanNotConnectableReason);//DBG_INFO("wlanNotConnectableReason");
							ASSERT(wifi.wlanNetwork.bMorePhyTypes == info.wlanNetwork.bMorePhyTypes);//DBG_INFO("bMorePhyTypes");
							ASSERT(memcmp(&wifi.wlanNetwork.dot11PhyTypes, &info.wlanNetwork.dot11PhyTypes, sizeof(DOT11_PHY_TYPE) * 8) == 0);//DBG_INFO("dot11PhyTypes");
							//ASSERT(wifi.wlanNetwork.wlanSignalQuality == info.wlanNetwork.wlanSignalQuality);	//DBG_INFO("wlanSignalQuality");
							ASSERT(wifi.wlanNetwork.bSecurityEnabled == info.wlanNetwork.bSecurityEnabled);//DBG_INFO("bSecurityEnabled");
							ASSERT(wifi.wlanNetwork.dot11DefaultAuthAlgorithm == info.wlanNetwork.dot11DefaultAuthAlgorithm);//DBG_INFO("dot11DefaultAuthAlgorithm");
							ASSERT(wifi.wlanNetwork.dot11DefaultCipherAlgorithm == info.wlanNetwork.dot11DefaultCipherAlgorithm);//DBG_INFO("dot11DefaultCipherAlgorithm");
							//ASSERT(wifi.wlanNetwork.dwFlags == info.wlanNetwork.dwFlags);	//DBG_INFO("dwFlags");
							ASSERT(wifi.wlanNetwork.dwReserved == info.wlanNetwork.dwReserved);//DBG_INFO("dwReserved");

							if (wifi.bHasProfile && info.bHasProfile)
							{
								if (wcscmp(wifi.wlanNetwork.strProfileName, info.wlanNetwork.strProfileName) != 0)
								{
									continue;
								}
								else
								{
									ASSERT(FALSE);
								}
							}

							if (wifi.wlanNetwork.dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED)
							{
								info.bIsCopy = TRUE;
								wifi.bIsCopy = FALSE;
							}
							else if (info.wlanNetwork.dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED)
							{
								info.bIsCopy = FALSE;
								wifi.bIsCopy = TRUE;
							}
							else
							{
								if ((wifi.wlanNetwork.dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE)
									&& (info.wlanNetwork.dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE))
								{
									ASSERT(FALSE);
								}
								else
								{
									if (wifi.wlanNetwork.dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE)
									{
										info.bIsCopy = TRUE;
										wifi.bIsCopy = FALSE;
									}
									if (info.wlanNetwork.dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE)
									{
										info.bIsCopy = FALSE;
										wifi.bIsCopy = TRUE;
									}
								}
							}
						}
					}
				}

				vecWifis.push_back(info);
				index++;
			}

			if (pConnectInfo != NULL) {
				WlanFreeMemory(pConnectInfo);
				pConnectInfo = NULL;
			}

			if (pNetworkList)
			{
				WlanFreeMemory(pNetworkList);
				pNetworkList = NULL;
			}

			break;  //only care interface 0
		}

		for (auto wifi : vecWifis)
		{
			if (!wifi.bIsCopy)
			{
				m_vecAvailableWifi.push_back(wifi);
				if (wifi.bIsConnected)
				{
					m_dwCurrentScore = wifi.dwScore;
				}
			}
		}

		std::sort(m_vecAvailableWifi.begin(), m_vecAvailableWifi.end(), compareFuncWifi);
	}

	if (pIfList)
	{
		WlanFreeMemory(pIfList);
		pIfList = NULL;
	}

	return m_vecAvailableWifi.size();
}

VOID CWifiMgr::UpdateCurrentWifiQuality(ULONG ulNewQuality)
{
	std::lock_guard<std::mutex> guard(m_mtxVec);

	DWORD dwNewScore = -1;
	for (WifiInfo& wifi : m_vecAvailableWifi)
	{
		if (wifi.bIsConnected)
		{
			wifi.ulSignalQuality = ulNewQuality;

			PWLAN_CONNECTION_ATTRIBUTES pConnectInfo = getConnectionAttr();

			getNetworkChannels(m_guidCurrentInf, &wifi.wlanNetwork, pConnectInfo, wifi.index, &wifi);

			wifi.dwScore = getScore(wifi);
			m_dwCurrentScore = wifi.dwScore;

			//DBG_INFO("new quality: %d, new score:%d", ulNewQuality, wifi.dwScore);
			break;
		}
	}

	std::sort(m_vecAvailableWifi.begin(), m_vecAvailableWifi.end(), compareFuncWifi);
}

PWLAN_CONNECTION_ATTRIBUTES CWifiMgr::getConnectionAttr()
{
	DWORD dwResult = 0;

	// variables used for WlanQueryInterfaces for opcode = wlan_intf_opcode_current_connection
	PWLAN_CONNECTION_ATTRIBUTES pConnectAttr = NULL;
	DWORD connectInfoSize = sizeof(WLAN_CONNECTION_ATTRIBUTES);
	WLAN_OPCODE_VALUE_TYPE opCode = wlan_opcode_value_type_invalid;

	dwResult = WlanQueryInterface(m_wlanHandle,
		&m_guidCurrentInf,
		wlan_intf_opcode_current_connection,
		NULL,
		&connectInfoSize,
		(PVOID*)&pConnectAttr,
		&opCode);

	if (dwResult != ERROR_SUCCESS)
	{
		DBG_ERROR("WlanQueryInterface() fail: %d.", dwResult);
	}
	else
	{
		CHAR szMAC[MAX_PATH] = { 0 };
		sprintf_s(szMAC, "%02X:%02X:%02X:%02X:%02X:%02X", pConnectAttr->wlanAssociationAttributes.dot11Bssid[0]
			, pConnectAttr->wlanAssociationAttributes.dot11Bssid[1]
			, pConnectAttr->wlanAssociationAttributes.dot11Bssid[2]
			, pConnectAttr->wlanAssociationAttributes.dot11Bssid[3]
			, pConnectAttr->wlanAssociationAttributes.dot11Bssid[4]
			, pConnectAttr->wlanAssociationAttributes.dot11Bssid[5]);

		DBG_TRACE("current interface connected.");
		DBG_TRACE("wlanAssociationAttributes.dot11Bssid: %hs", szMAC);
		DBG_TRACE("wlanAssociationAttributes.ulTxRate: %u kbs.", pConnectAttr->wlanAssociationAttributes.ulTxRate);
		DBG_TRACE("wlanAssociationAttributes.ulRxRate: %u kps.", pConnectAttr->wlanAssociationAttributes.ulRxRate);
	}

	return pConnectAttr;
}

VOID CWifiMgr::UpdateCurrentWifiConnect(DOT11_SSID dot11Ssid, WCHAR* pszProfileName)
{
	std::lock_guard<std::mutex> guard(m_mtxVec);

	std::string utf8ssid = util_string::get_utf8ssid(dot11Ssid);

	PWLAN_CONNECTION_ATTRIBUTES pConnAttr = getConnectionAttr();

	for (auto& wifi : m_vecAvailableWifi)
	{
		BOOL bOldState = wifi.bIsConnected;
		
		if (wifi.bHasProfile)
		{
			if (wcscmp(wifi.wlanNetwork.strProfileName, pszProfileName) == 0)
			{
				DBG_INFO("find connect 1 profile: %ws", wifi.wlanNetwork.strProfileName);

				wifi.bIsConnected = TRUE;
			}
			else
			{
				wifi.bIsConnected = FALSE;
			}
		}
		else
		{
			if (utf8ssid == wifi.utf8ssid)
			{
				DBG_INFO("find connect 2 ssid: %ws", util_string::utf8string2wstring(wifi.utf8ssid).c_str());
				wifi.bHasProfile = TRUE;
				wifi.iAutoConnect = getConnectType(pszProfileName);
				wcscpy_s(wifi.wlanNetwork.strProfileName, pszProfileName);

				wifi.bIsConnected = TRUE;
			}
			else
			{
				wifi.bIsConnected = FALSE;
			}
		}

		if(bOldState == wifi.bIsConnected)
		{
			continue;
		}
		
		if (wifi.bIsConnected)
		{
			if (pConnAttr == NULL)
			{
				break;
			}

			wifi.ulTxRateMbps = pConnAttr->wlanAssociationAttributes.ulTxRate / 1000;
			wifi.ulRxRateMbps = pConnAttr->wlanAssociationAttributes.ulRxRate / 1000;

			for (auto& channel : m_mapChannels[wifi.index])
			{
				if (memcmp(pConnAttr->wlanAssociationAttributes.dot11Bssid,
					channel.wlanBssEntry.dot11Bssid,
					sizeof(DOT11_MAC_ADDRESS)) == 0)
				{
					channel.bIsConnected = TRUE;

					wifi.ulFreqIndex = channel.wlanBssEntry.ulChCenterFrequency / 1000000;
					wifi.ulLinkQuality = channel.wlanBssEntry.uLinkQuality;
					wifi.lRssi = channel.wlanBssEntry.lRssi;
					break;
				}
				else
				{
					channel.bIsConnected = FALSE;
				}
			}

			wifi.dwScore = getScore(wifi);
			m_iConnectState = 3;
		}
		else
		{
			wifi.ulTxRateMbps = 0;
			wifi.ulRxRateMbps = 0;

			wifi.ulFreqIndex = m_mapChannels[wifi.index][0].wlanBssEntry.ulChCenterFrequency / 1000000;
			wifi.ulLinkQuality = m_mapChannels[wifi.index][0].wlanBssEntry.uLinkQuality;
			wifi.lRssi = m_mapChannels[wifi.index][0].wlanBssEntry.lRssi;

			for (auto& channel : m_mapChannels[wifi.index])
			{
				if (channel.bIsConnected)
				{
					channel.bIsConnected = FALSE;
					break;
				}
			}

			wifi.dwScore = getScore(wifi);
			m_dwCurrentScore = wifi.dwScore;
		}
	}

	if (pConnAttr != NULL) 
	{
		WlanFreeMemory(pConnAttr);
		pConnAttr = NULL;
	}

	std::sort(m_vecAvailableWifi.begin(), m_vecAvailableWifi.end(), compareFuncWifi);
}

VOID CWifiMgr::UpdateCurrentWifiDisConnect()
{
	std::lock_guard<std::mutex> guard(m_mtxVec);

	for (auto& wifi : m_vecAvailableWifi)
	{
		wifi.bIsConnected = FALSE;
	}
}

std::map<DWORD, std::vector<WifiChannel>> CWifiMgr::GetWiFiChannels()
{
	std::lock_guard<std::mutex> guard(m_mtxVec);

	return m_mapChannels;
}

VOID DumpWlanBssEntryInfo(DWORD index, PWLAN_BSS_ENTRY pBssEntry)
{
	std::string utf8ssid = util_string::get_utf8ssid(pBssEntry->dot11Ssid);

	DBG_TRACE("\tEntry: %d", index);
	DBG_TRACE("\t\tdot11Ssid: %ws", util_string::utf8string2wstring(utf8ssid).c_str());
	DBG_TRACE("\t\tdot11BssType: %d", pBssEntry->dot11BssType);
	DBG_TRACE("\t\tdot11BssPhyType: %d", pBssEntry->dot11BssPhyType);
	DBG_TRACE("\t\tulChCenterFrequency: %u kHz", pBssEntry->ulChCenterFrequency);
	DBG_TRACE("\t\tlRssi: %d dbM", pBssEntry->lRssi);
	DBG_TRACE("\t\tuLinkQuality: %u", pBssEntry->uLinkQuality);
	DBG_TRACE("\t\tusCapabilityInformation: 0x%04X", pBssEntry->usCapabilityInformation);
	DBG_TRACE("\t\twlanRateSet.uRateSetLength: %d", pBssEntry->wlanRateSet.uRateSetLength);
	DBG_TRACE("\t\tulIeOffset: %d", pBssEntry->ulIeOffset);
	DBG_TRACE("\t\tulIeSize: %d", pBssEntry->ulIeSize);
	DBG_TRACE("\t\tbInRegDomain: %hs", pBssEntry->bInRegDomain ? "TRUE" : "FALSE");

	CHAR szMAC[MAX_PATH] = { 0 };
	sprintf_s(szMAC, "%02X:%02X:%02X:%02X:%02X:%02X", pBssEntry->dot11Bssid[0]
		, pBssEntry->dot11Bssid[1]
		, pBssEntry->dot11Bssid[2]
		, pBssEntry->dot11Bssid[3]
		, pBssEntry->dot11Bssid[4]
		, pBssEntry->dot11Bssid[5]);
	DBG_TRACE("\t\tdot11Bssid: %hs", szMAC);

	for (DWORD m = 0; m < pBssEntry->wlanRateSet.uRateSetLength; m++)
	{
		if ((pBssEntry->wlanRateSet.usRateSet[m]) & 0x8000)
		{
			DBG_TRACE("\t\t\tBasic Rate(Mbps): %.1f", (pBssEntry->wlanRateSet.usRateSet[m] & 0x7fff) * 0.5);
		}
		else
		{
			DBG_TRACE("\t\t\tOther Rate(Mbps): %.1f", (pBssEntry->wlanRateSet.usRateSet[m] & 0x7fff) * 0.5);
		}
	}
}

VOID CWifiMgr::getNetworkChannels(GUID guidIf,
	PWLAN_AVAILABLE_NETWORK pNetwork,
	PWLAN_CONNECTION_ATTRIBUTES pConnectInfo,
	DWORD index,
	PWifiInfo info)
{
	DWORD dwResult = 0;

	PWLAN_BSS_LIST pBssList = NULL;
	dwResult = WlanGetNetworkBssList(m_wlanHandle,
		&guidIf,
		&pNetwork->dot11Ssid,
		pNetwork->dot11BssType,
		pNetwork->bSecurityEnabled,
		NULL,
		&pBssList);
	if (dwResult != ERROR_SUCCESS)
	{
		DBG_ERROR("WlanGetAvailableNetworkList() fail: %d", dwResult);
	}
	else
	{
		if (pBssList->dwNumberOfItems == 0)
		{
			DBG_ERROR("WlanGetAvailableNetworkList(): empty bss list");
			if (pBssList)
			{
				WlanFreeMemory(pBssList);
				pBssList = NULL;
			}
			return;
		}
		info->nChannels = pBssList->dwNumberOfItems;

		std::vector<WifiChannel> vecChannel;

		ULONG ulMaxFreqIndex = 0;
		ULONG uMaxLinkQuality = 0;
		LONG lMaxRssi = 0;
		BOOL bIsConnectedFound = FALSE;

		for (DWORD n = 0; n < pBssList->dwNumberOfItems; n++)
		{
			PWLAN_BSS_ENTRY pBssEntry = &pBssList->wlanBssEntries[n];

			DumpWlanBssEntryInfo(n, pBssEntry);

			WifiChannel channel = { 0 };
			memcpy(&channel.wlanBssEntry, pBssEntry, sizeof(WLAN_BSS_ENTRY));

			channel.ulFreqIndex = pBssEntry->ulChCenterFrequency / 1000000;

			switch (pBssEntry->dot11BssPhyType)
			{
			case dot11_phy_type_ofdm:	// = 4,   // 11a
				channel.dwProtoFlags |= FLAG_WIFI_2;
				break;
			case dot11_phy_type_hrdsss:	// = 5,   // 11b
				channel.dwProtoFlags |= FLAG_WIFI_1;
				break;
			case dot11_phy_type_erp:	// = 6,   // 11g
				channel.dwProtoFlags |= FLAG_WIFI_3;
				break;
			case dot11_phy_type_ht:		// = 7,   // 11n
				channel.dwProtoFlags |= FLAG_WIFI_4;
				break;
			case dot11_phy_type_vht:	// = 8,   // 11ac
				channel.dwProtoFlags |= FLAG_WIFI_5;
				break;
			case dot11_phy_type_he:		// = 10,  // 11ax
				channel.dwProtoFlags |= FLAG_WIFI_6;
				break;
			default:
				channel.dwProtoFlags |= FLAG_WIFI_0;
				break;
			}

			if (pBssEntry->uLinkQuality >= uMaxLinkQuality)
			{
				ulMaxFreqIndex = pBssEntry->ulChCenterFrequency / 1000000;
				uMaxLinkQuality = pBssEntry->uLinkQuality;
				lMaxRssi = pBssEntry->lRssi;
			}

			if (!bIsConnectedFound && pConnectInfo)
			{
				if (memcmp(pConnectInfo->wlanAssociationAttributes.dot11Bssid,
					pBssEntry->dot11Bssid,
					sizeof(DOT11_MAC_ADDRESS)) == 0)
				{
					bIsConnectedFound = TRUE;
					channel.bIsConnected = TRUE;

					DBG_TRACE("!!!find %ws connected!!!", util_string::utf8string2wstring(info->utf8ssid).c_str());

					info->ulFreqIndex = pBssEntry->ulChCenterFrequency / 1000000;
					info->ulLinkQuality = pBssEntry->uLinkQuality;
					info->lRssi = pBssEntry->lRssi;
				}
			}

			vecChannel.push_back(channel);
		}

		if (!bIsConnectedFound)
		{
			info->ulFreqIndex = ulMaxFreqIndex;
			info->ulLinkQuality = uMaxLinkQuality;
			info->lRssi = lMaxRssi;
		}

		if (info->ulFreqIndex == 0)
		{
			info->ulFreqIndex = ulMaxFreqIndex;
		}
		if (info->ulLinkQuality == 0)
		{
			info->ulLinkQuality = uMaxLinkQuality;
		}
		if (info->lRssi == 0)
		{
			info->lRssi = lMaxRssi;
		}

		std::sort(vecChannel.begin(), vecChannel.end(), compareFuncChannel);
		m_mapChannels[index] = vecChannel;
	}
	if (pBssList)
	{
		WlanFreeMemory(pBssList);
		pBssList = NULL;
	}
}

DWORD CWifiMgr::getScore(const WifiInfo& info)
{
	DWORD dwScore = 0;

	dwScore += info.ulSignalQuality * 0.85;		//85%
	dwScore += info.wlanNetwork.bSecurityEnabled ? 5 : 0;		//5%
	dwScore += (info.ulFreqIndex == 2) ? 0 : 4;		//4%
	dwScore += info.nGeneration;					//6%

	return dwScore;
}

int CWifiMgr::getConnectType(WCHAR* pszProfileName)
{
	int iAutoConnect = 0;
	DWORD dwResult = 0;
	PWCHAR pXmlContent = NULL;

	if (ERROR_SUCCESS == (dwResult = WlanGetProfile(m_wlanHandle,
		&m_guidCurrentInf, pszProfileName, NULL, &pXmlContent, NULL, NULL)))
	{
		std::wstring cstrXml(pXmlContent);

		size_t npos = std::wstring::npos;
		npos = cstrXml.find(L"<connectionMode>manual</connectionMode>");
		if (npos != std::wstring::npos)
		{
			DBG_TRACE("manual wifi");
			iAutoConnect = 1;
		}
		npos = cstrXml.find(L"<connectionMode>auto</connectionMode>");
		if (npos != std::wstring::npos)
		{
			DBG_TRACE("auto wifi");
			iAutoConnect = 2;
		}
	}
	else
	{
		DBG_ERROR("WlanGetProfile fail(%d): %ws", dwResult, pszProfileName);
	}
	if (pXmlContent)
	{
		WlanFreeMemory(pXmlContent);
		pXmlContent = NULL;
	}

	return iAutoConnect;
}

DWORD CWifiMgr::Rescan()
{
	if (m_wlanHandle == NULL)
	{
		DBG_ERROR("Invalid Wlan Hanle.");
		return -1;
	}

	DWORD dwResult = 0;
	PWLAN_INTERFACE_INFO_LIST pIfList = NULL;

	dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
	if (dwResult != ERROR_SUCCESS)
	{
		DBG_ERROR("WlanEnumInterfaces() fail: %d.", dwResult);
		return dwResult;
	}

	if (pIfList->dwNumberOfItems == 0)// has no wireless netcard
	{
		DBG_INFO("no Wlan Device found");
		WlanFreeMemory(pIfList);
		pIfList = NULL;

		return -2;
	}

	for (DWORD i = 0; i < pIfList->dwNumberOfItems; i++)
	{
		PWLAN_INTERFACE_INFO pIfInfo = (WLAN_INTERFACE_INFO*)&pIfList->InterfaceInfo[i];

		// WlanScan will refresh WIFIList with 4 seconds
		dwResult = WlanScan(m_wlanHandle, (const GUID*)(&pIfInfo->InterfaceGuid), NULL, NULL, NULL);
		if (dwResult != ERROR_SUCCESS)
		{
			DBG_ERROR("WlanScan() failed %d: %d", i, dwResult);
		}
		else
		{
			DBG_INFO("WlanScan() ok %d", i);
		}
	}
	WlanFreeMemory(pIfList);
	pIfList = NULL;

	return 0;
}

//connect a wifi with profile
DWORD CWifiMgr::ConnectByProfile(WifiInfo info, const WCHAR* pProfileName)
{
	WLAN_CONNECTION_PARAMETERS wlanConnPara;
	memset(&wlanConnPara, 0, sizeof(wlanConnPara));

	DOT11_SSID ssid = { 0 };

	if (wcslen(pProfileName) > 0)
	{
		wlanConnPara.wlanConnectionMode = wlan_connection_mode_profile; 
		wlanConnPara.strProfile = pProfileName;               
		wlanConnPara.pDot11Ssid = NULL;                                 
	}
	else
	{
		wlanConnPara.wlanConnectionMode = wlan_connection_mode_discovery_secure;
		wlanConnPara.strProfile = NULL;  

		wlanConnPara.pDot11Ssid = &info.wlanNetwork.dot11Ssid;
	}
	wlanConnPara.dot11BssType = info.wlanNetwork.dot11BssType;			      
	//wlanConnPara.pDesiredBssidList = NULL;                       
	wlanConnPara.dwFlags = WLAN_CONNECTION_HIDDEN_NETWORK;       

	DWORD dwRes = 0;
	if (ERROR_SUCCESS != (dwRes = WlanConnect(m_wlanHandle, &info.guidIf, &wlanConnPara, NULL)))
	{
		WCHAR bufReason[MAX_PATH] = { 0 };
		if (ERROR_SUCCESS == WlanReasonCodeToString(dwRes, MAX_PATH, bufReason, NULL))
		{
			DBG_ERROR("WlanConnect() failed(%d): %ws", dwRes, bufReason);
		}
		else
		{
			DBG_ERROR("WlanConnect() failed: %d", dwRes);
		}
	}
	else
	{
		DBG_INFO("WlanConnect() ok: %ws", util_string::utf8string2wstring(info.utf8ssid).c_str());
	}

	return dwRes;
}

const wchar_t formatProfile[] =
L"<?xml version=\"1.0\"?>"\
"<WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\">"\
"<name>%ws</name>"\
"<SSIDConfig>"\
"<SSID>"\
"<hex>%hs</hex>"\
"</SSID>"\
"</SSIDConfig>"\
"<connectionType>ESS</connectionType>"\
"<connectionMode>%hs</connectionMode>"\
"<MSM>"\
"<security>"\
"<authEncryption>"\
"<authentication>%hs</authentication>"\
"<encryption>%hs</encryption>"\
"<useOneX>false</useOneX>"\
"</authEncryption>"\
"<sharedKey>"\
"<keyType>passPhrase</keyType>"\
"<protected>false</protected>"\
"<keyMaterial>%hs</keyMaterial>"\
"</sharedKey>"\
"</security>"\
"</MSM>"\
"<MacRandomization xmlns = \"http://www.microsoft.com/networking/WLAN/profile/v3\">"\
"<enableRandomization>false</enableRandomization>"\
"<randomizationSeed>%u</randomizationSeed>"\
"</MacRandomization>"\
"</WLANProfile>"\
;

bool CWifiMgr::isProfileNameExists(std::wstring wstrProfile)
{
	for (const auto& profile : m_vecProfiles)
	{
		if (profile.indexIf == 0)   //only care index 0 interface
		{
			if (wstrProfile.compare(profile.wszProfileName) == 0)
			{
				return true;
			}
		}
	}

	return false;
}

std::string ssid2hex(const char* ssid)
{
	std::string strHex;
	char hex[MAX_PATH] = { 0 };
	for (size_t i = 0; i < strlen(ssid); i++)
	{
		sprintf_s(hex, "%.2X", (unsigned char)ssid[i]);
		strHex += hex;
	}

	return strHex;
}

//connect a wifi with passcode
DWORD CWifiMgr::ConnectByPasscode(WifiInfo info, std::string ssid, std::string pin, BOOL bAutoConnect)
{
	DWORD dwResult = 0;

	wchar_t wszProfileXml[1024] = { 0 };
	unsigned int    number;
	errno_t         err;

	err = rand_s(&number);

	std::wstring wstrProfile;
	std::wstring wstrSsid;
	std::string strHex;

	if (info.utf8ssid.length() == 0)
	{
		wstrProfile = util_string::utf8string2wstring(ssid);
		strHex = ssid2hex(ssid.c_str());
	}
	else
	{
		char ucSSID[DOT11_SSID_MAX_LENGTH + 1] = { 0 };
		memcpy(ucSSID, info.wlanNetwork.dot11Ssid.ucSSID, info.wlanNetwork.dot11Ssid.uSSIDLength);

		wstrProfile = util_string::utf8string2wstring(info.utf8ssid);
		strHex = ssid2hex(ucSSID);
	}
	wstrSsid = wstrProfile;

	int index = 2;
	while (isProfileNameExists(wstrProfile))
	{
		wstrProfile = wstrSsid + std::wstring(L" ") + std::to_wstring(index++);
	}

	char szAuth[16] = { 0 };
	char szEnc[16] = { 0 };
	if (info.wlanNetwork.dot11DefaultAuthAlgorithm == DOT11_AUTH_ALGO_WPA_PSK)   //WPA-Personal
	{
		strcpy_s(szAuth, "WPAPSK");
		strcpy_s(szEnc, "TKIP");
	}
	else if (info.wlanNetwork.dot11DefaultAuthAlgorithm == DOT11_AUTH_ALGO_RSNA_PSK)   //WPA2-Personal
	{
		strcpy_s(szAuth, "WPA2PSK");
		strcpy_s(szEnc, "AES");
	}
	else if (info.wlanNetwork.dot11DefaultAuthAlgorithm == DOT11_AUTH_ALGO_WPA3_SAE)   //WPA3-Personal
	{
		strcpy_s(szAuth, "WPA3SAE");
		strcpy_s(szEnc, "AES");
	}
	else
	{
		DBG_ERROR("auth not support: %d", info.wlanNetwork.dot11DefaultAuthAlgorithm);
		return -1;
	}

	swprintf_s(wszProfileXml,
		formatProfile,
		wstrProfile.c_str(),
		strHex.c_str(),   //wstrSsid.c_str(), not support ANSI name 
		bAutoConnect?"auto":"manual",
		szAuth,
		szEnc,
		pin.c_str(),
		number);

	//WLAN_CONNECTION_PARAMETERS wlanConnPara;
	//memset(&wlanConnPara, 0, sizeof(wlanConnPara));
	//
	//wlanConnPara.wlanConnectionMode = wlan_connection_mode_temporary_profile; 
	//wlanConnPara.strProfile = wszProfileXml;                
	//wlanConnPara.pDot11Ssid = NULL;                    
	//
	//wlanConnPara.dot11BssType = info.wlanNetwork.dot11BssType;				//dot11_BSS_type_any,I do not need it this time.       
	////wlanConnPara.pDesiredBssidList = NULL;                          // the desired BSSID list is empty
	//wlanConnPara.dwFlags = WLAN_CONNECTION_HIDDEN_NETWORK;          //it works on my WIN78
	//
	//dwResult = WlanConnect(m_wlanHandle, &info.guidIf, &wlanConnPara, NULL);
	//
	//if (dwResult != ERROR_SUCCESS)
	//{
	//	DBG_ERROR("WlanConnect() fail: %d", dwResult);
	//}
	//return dwResult;
	
	DWORD dwReasonCode = 0;
	dwResult = WlanSetProfile(m_wlanHandle,
		&info.guidIf,
		0,
		wszProfileXml,
		NULL,
		TRUE,
		NULL,
		&dwReasonCode);

	if (dwResult != ERROR_SUCCESS)
	{
		switch (dwResult)
		{
		case ERROR_ACCESS_DENIED:		DBG_ERROR("WlanSetProfile() fail: ERROR_ACCESS_DENIED");	break;
		case ERROR_ALREADY_EXISTS:		DBG_ERROR("WlanSetProfile() fail: ERROR_ALREADY_EXISTS");	break;
		case ERROR_INVALID_PARAMETER:	DBG_ERROR("WlanSetProfile() fail: ERROR_INVALID_PARAMETER");	break;
		case ERROR_NO_MATCH:			DBG_ERROR("WlanSetProfile() fail: ERROR_NO_MATCH");	break;
		case ERROR_BAD_PROFILE:			DBG_ERROR("WlanSetProfile() fail: ERROR_BAD_PROFILE");	break;
		default:
			DBG_ERROR("WlanSetProfile() fail: %d", dwResult);
		}
		
		WCHAR bufReason[MAX_PATH] = { 0 };
		if (ERROR_SUCCESS == WlanReasonCodeToString(dwReasonCode, MAX_PATH, bufReason, NULL))
		{
			DBG_ERROR("dwReasonCode: %ws", bufReason);
		}
		return dwResult;
	}

	WCHAR wszProfileName[MAX_PATH] = { 0 };
	swprintf_s(wszProfileName, L"%ws", wstrProfile.c_str());

	return ConnectByProfile(info, wszProfileName);
}

const wchar_t formatProfile2[] =
L"<?xml version=\"1.0\"?>"\
"<WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\">"\
"<name>%ws</name>"\
"<SSIDConfig>"\
"<SSID>"\
"<hex>%hs</hex>"\
"</SSID>"\
"</SSIDConfig>"\
"<connectionType>ESS</connectionType>"\
"<connectionMode>%hs</connectionMode>"\
"<MSM>"\
"<security>"\
"<authEncryption>"\
"<authentication>open</authentication>"\
"<encryption>none</encryption>"\
"<useOneX>false</useOneX>"\
"</authEncryption>"\
"</security>"\
"</MSM>"\
"<MacRandomization xmlns = \"http://www.microsoft.com/networking/WLAN/profile/v3\">"\
"<enableRandomization>false</enableRandomization>"\
"<randomizationSeed>%u</randomizationSeed>"\
"</MacRandomization>"\
"</WLANProfile>"\
;

//connect to a open wifi
DWORD CWifiMgr::ConnectOpenWifi(WifiInfo info, BOOL bAutoConnect)
{
	DWORD dwResult = 0;

	wchar_t wszProfileXml[1024] = { 0 };
	unsigned int    number;
	errno_t         err;

	err = rand_s(&number);

	std::wstring wstrProfile = util_string::utf8string2wstring(std::string(info.utf8ssid));
	std::wstring wstrSsid = wstrProfile;

	char ucSSID[DOT11_SSID_MAX_LENGTH + 1] = { 0 };
	memcpy(ucSSID, info.wlanNetwork.dot11Ssid.ucSSID, info.wlanNetwork.dot11Ssid.uSSIDLength);
	std::string strHex = ssid2hex(ucSSID);

	int index = 2;
	while (isProfileNameExists(wstrProfile))
	{
		wstrProfile = wstrSsid + std::wstring(L" ") + std::to_wstring(index++);
	}

	swprintf_s(wszProfileXml,
		formatProfile2,
		wstrProfile.c_str(),
		strHex.c_str(),   
		bAutoConnect ? "auto" : "manual",
		number);

	DWORD dwReasonCode = 0;
	dwResult = WlanSetProfile(m_wlanHandle,
		&info.guidIf,
		0,
		wszProfileXml,
		NULL,
		TRUE,
		NULL,
		&dwReasonCode);

	if (dwResult != ERROR_SUCCESS)
	{
		switch (dwResult)
		{
		case ERROR_ACCESS_DENIED:		DBG_ERROR("WlanSetProfile() fail: ERROR_ACCESS_DENIED");	break;
		case ERROR_ALREADY_EXISTS:		DBG_ERROR("WlanSetProfile() fail: ERROR_ALREADY_EXISTS");	break;
		case ERROR_INVALID_PARAMETER:	DBG_ERROR("WlanSetProfile() fail: ERROR_INVALID_PARAMETER");	break;
		case ERROR_NO_MATCH:			DBG_ERROR("WlanSetProfile() fail: ERROR_NO_MATCH");	break;
		case ERROR_BAD_PROFILE:			DBG_ERROR("WlanSetProfile() fail: ERROR_BAD_PROFILE");	break;
		default:
			DBG_ERROR("WlanSetProfile() fail: %d", dwResult);
		}
		
		WCHAR bufReason[MAX_PATH] = { 0 };
		if (ERROR_SUCCESS == WlanReasonCodeToString(dwReasonCode, MAX_PATH, bufReason, NULL))
		{
			DBG_ERROR("dwReasonCode: %ws", bufReason);
		}
		return dwResult;
	}

	wchar_t wszProfileName[MAX_PATH] = { 0 };
	swprintf_s(wszProfileName, L"%ws", wstrProfile.c_str());

	return ConnectByProfile(info, wszProfileName);
}

DWORD CWifiMgr::DisConnect(DWORD dwIndexIf)
{
	DWORD dwResult = 0;

	for (const auto& info:m_vecAvailableWifi)
	{
		if (dwIndexIf == info.indexIf)
		{
			dwResult = WlanDisconnect(m_wlanHandle, &info.guidIf, NULL);
			if (dwResult != ERROR_SUCCESS)
			{
				DBG_ERROR("WlanDisconnect() fail: %d", dwResult);
			}
			break;
		}
	}

	return dwResult;
}

DWORD CWifiMgr::Forget(WCHAR* pwszProfileName)
{
	DWORD dwResult = WlanDeleteProfile(m_wlanHandle, &m_guidCurrentInf, pwszProfileName, NULL);
	if (dwResult != ERROR_SUCCESS)
	{
		DBG_ERROR("WlanDeleteProfile() fail: %d", dwResult);
	}
	else
	{
		for (auto& info : m_vecAvailableWifi)
		{
			if (info.bHasProfile && wcscmp(pwszProfileName, info.wlanNetwork.strProfileName) == 0)
			{
				info.bHasProfile = false;
				info.iAutoConnect = 0;
			}
		}
	}

	return dwResult;
}

BOOL CWifiMgr::isConnected(DWORD dwIndexIf)
{
	BOOL bResult = FALSE;

	for (const auto& info : m_vecAvailableWifi)
	{
		if (dwIndexIf == info.indexIf)
		{
			if (info.bIsConnected)
			{
				bResult = TRUE;
				break;
			}
		}
	}

	return bResult;
}

BOOL CWifiMgr::GetRadioState()
{
	return m_bRadioState;
}

BOOL CWifiMgr::GetWlanSvcState()
{
	return m_bWlanSvcState;
}

VOID CWifiMgr::SetRadioState(BOOL bState)
{
	m_bRadioState = bState;
}

VOID CWifiMgr::SetLastConnected(DOT11_SSID ssid)
{
	m_strLastConnSSID = util_string::get_utf8ssid(ssid);
}

VOID CWifiMgr::UpdateConnectivity()
{
	if (!m_bIsConnected)
	{
		m_guidCurrentConn = GUID_NULL;
		m_dwConnectivity = 0;
		m_iConnectState = 0;
	}
	else
	{
		ConnInfo info = Util_NetMgr::GetConnInfo(m_guidCurrentInf);
		m_guidCurrentConn = info.guidConn;
		m_dwConnectivity = info.dwConnectivity;

		if (m_dwConnectivity == 0)
		{
			DBG_ERROR("ASSERT FALSE!!!!!");
		}

		if ((m_dwConnectivity & NLM_CONNECTIVITY::NLM_CONNECTIVITY_IPV4_INTERNET) ||
			(m_dwConnectivity & NLM_CONNECTIVITY::NLM_CONNECTIVITY_IPV6_INTERNET))
		{
			DBG_TRACE("has internet");
			m_iConnectState = 1;
		}
		else
		{
			DBG_TRACE("no internet");
			m_iConnectState = 3;
		}
	}
}

//0 disconnected,  1 connected with internet, 2 connecting, 3 connected no internet
int	CWifiMgr::GetConnectState()
{
	if (m_iConnectState == 0)
	{
		DBG_ERROR("ASSERT FALSE!!!!!");
	}
	return m_iConnectState;
}


VOID CWifiMgr::SetProfileAuto2Manual(std::string utf8ssid)
{
	DWORD dwResult = 0;

	for (auto& wifi : m_vecAvailableWifi)
	{
		if (wifi.utf8ssid == utf8ssid)
		{
			if (wifi.iAutoConnect == 1)
			{
				return;
			}

			PWCHAR pXmlContent = NULL;
			dwResult = WlanGetProfile(m_wlanHandle,
				&wifi.guidIf,
				wifi.wlanNetwork.strProfileName,
				NULL,
				&pXmlContent,
				NULL, NULL);
			if (ERROR_SUCCESS != dwResult)
			{
				DBG_ERROR("WlanGetProfile() failed: %d", dwResult);
			}
			else
			{
				std::wstring cstrXml(pXmlContent);

				size_t pos = cstrXml.find(L"<connectionMode>manual</connectionMode>");
				if (pos != std::wstring::npos)
				{
					cstrXml.replace(pos, wcslen(L"<connectionMode>manual</connectionMode>"), L"<connectionMode>auto</connectionMode>");

					DWORD dwReasonCode = 0;
					dwResult = WlanSetProfile(m_wlanHandle,
						&wifi.guidIf,
						0,
						cstrXml.c_str(),
						NULL,
						TRUE,
						NULL,
						&dwReasonCode);
					if (ERROR_SUCCESS != dwResult)
					{
						DBG_ERROR("WlanSetProfile() failed: %d, reason code: %d", dwResult, dwReasonCode);
					}
					else
					{
						DBG_INFO("WlanSetProfile() ok");
					}
				}
			}
			if (pXmlContent)
			{
				WlanFreeMemory(pXmlContent);
				pXmlContent = NULL;
			}
			return;
		}
	}
}