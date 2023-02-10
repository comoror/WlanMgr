#include "pch.h"
#include <algorithm>
#include <stdlib.h>
#include <sstream>
#include <iomanip>
#include "CWifiMgr.h"

#pragma comment(lib, "Wlanapi.lib")

extern ConnInfo WR_GetConnInfo(GUID guidIf);

CWifiMgr::CWifiMgr():
	m_bRadioState(TRUE),
	m_bHasAutoWifi(FALSE),
	m_bIsConnected(FALSE),
	m_guidCurrentInf(GUID_NULL),
	m_guidCurrentConn(GUID_NULL),
	m_dwConnectivity(0)
{
	DBG_TRACE("CWifiMgr");

	memset(m_szLastConnSSID, 0, DOT11_SSID_MAX_LENGTH + 1);

	DWORD dwRes = 0;
	DWORD dwClientVersion = 2;   //2：Client version for Windows Vista and Windows Server 2008
	DWORD dwCurVersion = 0;
	if ((dwRes = WlanOpenHandle(dwClientVersion, NULL, &dwCurVersion, &m_wlanHandle)) != ERROR_SUCCESS)
	{
		DBG_ERROR("WlanOpenHandle() fail: %d", dwRes);
		m_wlanHandle = NULL;
	}
	else
	{
		DBG_INFO("WlanOpenHandle() ok.");
	}

	Rescan();   //init wifi list
}

CWifiMgr::~CWifiMgr()
{
	DBG_TRACE("~CWifiMgr");

	m_vecAvailableWifi.clear();
	m_vecProfiles.clear();

	if (m_wlanHandle != NULL)
	{
		WlanCloseHandle(m_wlanHandle, NULL);
		m_wlanHandle = NULL;
	}
}

DWORD CWifiMgr::CheckWlan()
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
		DBG_TRACE("Wlan Device count: %d", pIfList->dwNumberOfItems);
		WlanFreeMemory(pIfList);
		pIfList = NULL;
	}

	return dwResult;
}

DWORD CWifiMgr::Reset()
{
	DBG_TRACE("Reset");

	m_bRadioState = TRUE;
	m_bHasAutoWifi = FALSE;
	//m_bIsConnected = FALSE;
	//m_guidCurrentInf = GUID_NULL;
	m_guidCurrentConn = GUID_NULL;
	m_dwConnectivity = 0;

	m_vecAvailableWifi.clear();
	m_vecProfiles.clear();

	if (m_wlanHandle != NULL)
	{
		WlanCloseHandle(m_wlanHandle, NULL);
		m_wlanHandle = NULL;
	}

	DWORD dwRes = 0;
	DWORD dwClientVersion = 2;   //2：Client version for Windows Vista and Windows Server 2008
	DWORD dwCurVersion = 0;
	if ((dwRes = WlanOpenHandle(dwClientVersion, NULL, &dwCurVersion, &m_wlanHandle)) != ERROR_SUCCESS)
	{
		DBG_ERROR("WlanOpenHandle() fail: %d", dwRes);
		m_wlanHandle = NULL;
	}
	else
	{
		DBG_INFO("WlanOpenHandle() ok.");
	}

	Rescan();   //init wifi list

	return dwRes;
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
		// 注册消息通知回调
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
	return ch1.ulLinkQuality > ch2.ulLinkQuality;
}

std::vector<WifiInfo> CWifiMgr::GetAvailableWiFi()
{
	std::lock_guard<std::mutex> guard(m_mtxVec);

	return m_vecAvailableWifi;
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

	if (pIfList->dwNumberOfItems == 0)// 网卡数为0
	{
		DBG_INFO("no Wlan Device found");
	}
	else
	{
		DWORD index = 0;

		for (DWORD i = 0; i < pIfList->dwNumberOfItems; i++)
		{
			PWLAN_INTERFACE_INFO pIfInfo = (WLAN_INTERFACE_INFO*)&pIfList->InterfaceInfo[i];

			DBG_TRACE("Interface: %d", i);
			DBG_TRACE("Interface: %hs", util_string::guid_to_string(pIfInfo->InterfaceGuid).c_str());
			m_guidCurrentInf = pIfInfo->InterfaceGuid;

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

			// variables used for WlanQueryInterfaces for opcode = wlan_intf_opcode_current_connection
			PWLAN_CONNECTION_ATTRIBUTES pConnectInfo = NULL;
			DWORD connectInfoSize = sizeof(WLAN_CONNECTION_ATTRIBUTES);
			WLAN_OPCODE_VALUE_TYPE opCode = wlan_opcode_value_type_invalid;

			// If interface state is connected, call WlanQueryInterface
			// to get current connection attributes
			if (pIfInfo->isState == wlan_interface_state_connected)
			{
				m_bIsConnected = TRUE;
				if (m_guidCurrentConn == GUID_NULL)
				{
					ConnInfo info = WR_GetConnInfo(pIfInfo->InterfaceGuid);
					m_dwConnectivity = info.dwConnectivity;
					m_guidCurrentConn = info.guidConn;
				}

				dwResult = WlanQueryInterface(m_wlanHandle,
					&pIfInfo->InterfaceGuid,
					wlan_intf_opcode_current_connection,
					NULL,
					&connectInfoSize,
					(PVOID*)&pConnectInfo,
					&opCode);

				if (dwResult != ERROR_SUCCESS)
				{
					DBG_ERROR("WlanQueryInterface() fail: %hs.", dwResult);
				}
				else
				{	
					CHAR szMAC[MAX_PATH] = { 0 };
					sprintf_s(szMAC, "%02X:%02X:%02X:%02X:%02X:%02X", pConnectInfo->wlanAssociationAttributes.dot11Bssid[0]
						, pConnectInfo->wlanAssociationAttributes.dot11Bssid[1]
						, pConnectInfo->wlanAssociationAttributes.dot11Bssid[2]
						, pConnectInfo->wlanAssociationAttributes.dot11Bssid[3]
						, pConnectInfo->wlanAssociationAttributes.dot11Bssid[4]
						, pConnectInfo->wlanAssociationAttributes.dot11Bssid[5]);

					DBG_TRACE("current interface connected.");
					DBG_TRACE("wlanAssociationAttributes.dot11Bssid: %hs", szMAC);
					DBG_TRACE("wlanAssociationAttributes.ulTxRate: %u kbs.", pConnectInfo->wlanAssociationAttributes.ulTxRate);
					DBG_TRACE("wlanAssociationAttributes.ulRxRate: %u kps.", pConnectInfo->wlanAssociationAttributes.ulRxRate);
				}
			}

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

			for (DWORD j = 0; j < pNetworkList->dwNumberOfItems; j++)
			{
				PWLAN_AVAILABLE_NETWORK pNetwork = &pNetworkList->Network[j];

				//获取SSID
				char ucSSID[DOT11_SSID_MAX_LENGTH + 1] = { 0 };
				memcpy(ucSSID, pNetwork->dot11Ssid.ucSSID, pNetwork->dot11Ssid.uSSIDLength);
				//utf8ToUnicode(info.cstrSSID, ssid);

				bool bAlreadyExist = false;
				for (const WifiInfo& info : m_vecAvailableWifi)
				{
					if (strcmp(info.szSSID, ucSSID) == 0)
					{
						DBG_TRACE("Already Exist: %hs.", info.szSSID);
						bAlreadyExist = TRUE;
					}
				}
				if (bAlreadyExist)
					continue;

				DBG_TRACE("Network: %d", j);
				DBG_TRACE("\tLength:%u, SSID: %hs", pNetwork->dot11Ssid.uSSIDLength, ucSSID);
				//DBG_TRACE("\twlanSignalQuality: %d", pNetwork->wlanSignalQuality);
				DBG_TRACE("\tConnected: %hs", (pNetwork->dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) ? "True" : "False");
				//DBG_TRACE("\tHas Profile: %hs", (pNetwork->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE) ? "True" : "False");
				//DBG_TRACE("\tConnectable: %hs", (pNetwork->bNetworkConnectable) ? "True" : "False");
				//DBG_TRACE("\tSecurityEnabled: %hs", (pNetwork->bSecurityEnabled) ? "True" : "False");
				DBG_TRACE("\tNetworkConnectable: %hs", (pNetwork->bNetworkConnectable) ? "True" : "False");
				DBG_TRACE("\tdot11DefaultAuthAlgorithm: %d", pNetwork->dot11DefaultAuthAlgorithm);
				DBG_TRACE("\tdot11DefaultCipherAlgorithm: %d", pNetwork->dot11DefaultCipherAlgorithm);
				DBG_TRACE("\tdot11BssType: %d", pNetwork->dot11BssType);
				if (!pNetwork->bNetworkConnectable)
				{
					DBG_TRACE("wlanNotConnectableReason: %d", pNetwork->wlanNotConnectableReason);
					continue;
				}

				WifiInfo info = { 0 };

				info.indexIf = i;
				info.guidIf = pIfInfo->InterfaceGuid;

				wcscpy_s(info.wszProfileName, pNetwork->strProfileName);
				strcpy_s(info.szSSID, ucSSID);

				info.nProtos = pNetwork->uNumberOfPhyTypes;
				strcpy_s(info.szProtos, "WiFi ");
				for (DWORD n = 0; n < pNetwork->uNumberOfPhyTypes; n++)
				{
					if (n > 0)
					{
						strcat_s(info.szProtos, "/");
					}
					switch (pNetwork->dot11PhyTypes[n])
					{
					case dot11_phy_type_ofdm:	// = 4,   // 11a
						info.nGeneration = max(info.nGeneration, 2);
						strcat_s(info.szProtos, "2");
						break;
					case dot11_phy_type_hrdsss:	// = 5,   // 11b
						info.nGeneration = max(info.nGeneration, 1);
						strcat_s(info.szProtos, "1");
						break;
					case dot11_phy_type_erp:	// = 6,   // 11g
						info.nGeneration = max(info.nGeneration, 3);
						strcat_s(info.szProtos, "3");
						break;
					case dot11_phy_type_ht:		// = 7,   // 11n
						info.nGeneration = max(info.nGeneration, 4);
						strcat_s(info.szProtos, "4");
						break;
					case dot11_phy_type_vht:	// = 8,   // 11ac
						info.nGeneration = max(info.nGeneration, 5);
						strcat_s(info.szProtos, "5");
						break;
					case dot11_phy_type_he:		// = 10,  // 11ax
						info.nGeneration = max(info.nGeneration, 6);
						strcat_s(info.szProtos, "6");
						break;
					default:
						strcat_s(info.szProtos, "?");
						break;
					}
					DBG_TRACE("\tdot11PhyTypes:%d", pNetwork->dot11PhyTypes[n]);
				}

				info.ulSignalStrength = pNetwork->wlanSignalQuality;
				info.bIsConnected = (pNetwork->dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) ? TRUE : FALSE;
				info.bHasProfile = (pNetwork->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE) ? TRUE : FALSE;
				info.bNetworkConnectable = (pNetwork->bNetworkConnectable) ? TRUE : FALSE;
				info.bSecurityEnabled = (pNetwork->bSecurityEnabled) ? TRUE : FALSE;

				info.dot11BssType = pNetwork->dot11BssType;
				info.dot11DefaultAuthAlgorithm = pNetwork->dot11DefaultAuthAlgorithm;
				info.dot11DefaultCipherAlgorithm = pNetwork->dot11DefaultCipherAlgorithm;

				if (info.bIsConnected)
				{
					SetLastConnected(pNetwork->dot11Ssid);
				}

				if (pNetwork->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE)
				{
					PWCHAR pXmlContent = NULL;
					if (ERROR_SUCCESS != (dwResult = WlanGetProfile(m_wlanHandle,
						&pIfInfo->InterfaceGuid, pNetwork->strProfileName, NULL, &pXmlContent, NULL, NULL)))
					{
						DBG_ERROR("WlanGetProfile() failed: %d", dwResult);
						info.bAutoConnect = FALSE;
					}
					else
					{
						std::wstring cstrXml(pXmlContent);

						size_t n = cstrXml.find(L"<connectionMode>manual</connectionMode>");
						info.bAutoConnect = (n != std::wstring::npos) ? FALSE : TRUE;
					}
					if (pXmlContent)
					{
						WlanFreeMemory(pXmlContent);
						pXmlContent = NULL;
					}

					if (!m_bHasAutoWifi && info.bAutoConnect)
					{
						m_bHasAutoWifi = true;
					}
				}

				BOOL bSkip = getNetworkChannels(pIfInfo, pNetwork, pConnectInfo, index, &info);

				if (bSkip)
					continue;

				info.index = index;

				info.dwScore = getScore(info);

				m_vecAvailableWifi.push_back(info);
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

	for (WifiInfo& wifi : m_vecAvailableWifi)
	{
		if (wifi.bIsConnected)
		{
			wifi.ulSignalStrength = ulNewQuality;

			wifi.dwScore = getScore(wifi);
			break;
		}
	}

	std::sort(m_vecAvailableWifi.begin(), m_vecAvailableWifi.end(), compareFuncWifi);
}

std::map<DWORD, std::vector<WifiChannel>> CWifiMgr::GetWiFiChannels()
{
	std::lock_guard<std::mutex> guard(m_mtxVec);

	return m_mapChannels;
}


bool CWifiMgr::getNetworkChannels(PWLAN_INTERFACE_INFO pIfInfo,
	PWLAN_AVAILABLE_NETWORK pNetwork,
	PWLAN_CONNECTION_ATTRIBUTES pConnectInfo,
	DWORD index,
	PWifiInfo info)
{
	DWORD dwResult = 0;
	bool bSkip = false;

	PWLAN_BSS_LIST pBssList = NULL;
	dwResult = WlanGetNetworkBssList(m_wlanHandle,
		&pIfInfo->InterfaceGuid,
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
		info->nChannels = pBssList->dwNumberOfItems;

		std::vector<WifiChannel> vecChannel;

		ULONG uMaxLinkQuality = 0;

		for (DWORD n = 0; n < pBssList->dwNumberOfItems; n++)
		{
			PWLAN_BSS_ENTRY pBssEntry = &pBssList->wlanBssEntries[n];

			DBG_TRACE("\tEntry: %d", n);
			DBG_TRACE("\t\tdot11Ssid: %hs", pBssEntry->dot11Ssid.ucSSID);
			DBG_TRACE("\t\tdot11BssPhyType: %d", pBssEntry->dot11BssPhyType);
			DBG_TRACE("\t\tulChCenterFrequency: %u kHz", pBssEntry->ulChCenterFrequency);
			DBG_TRACE("\t\tlRssi: %d dbM", pBssEntry->lRssi);
			DBG_TRACE("\t\tuLinkQuality: %u", pBssEntry->uLinkQuality);
			DBG_TRACE("\t\tusCapabilityInformation: 0x%04X", pBssEntry->usCapabilityInformation);
			DBG_TRACE("\t\twlanRateSet.uRateSetLength: %d", pBssEntry->wlanRateSet.uRateSetLength);
			DBG_TRACE("\t\tulIeOffset: %d", pBssEntry->ulIeOffset);
			DBG_TRACE("\t\tulIeSize: %d", pBssEntry->ulIeSize);

			CHAR szMAC[MAX_PATH] = { 0 };
			sprintf_s(szMAC, "%02X:%02X:%02X:%02X:%02X:%02X", pBssEntry->dot11Bssid[0]
				, pBssEntry->dot11Bssid[1]
				, pBssEntry->dot11Bssid[2]
				, pBssEntry->dot11Bssid[3]
				, pBssEntry->dot11Bssid[4]
				, pBssEntry->dot11Bssid[5]);
			DBG_TRACE("\t\tdot11Bssid: %hs", szMAC);

			if (pBssEntry->uLinkQuality > uMaxLinkQuality)
			{
				info->ulFreqIndex = pBssEntry->ulChCenterFrequency / 1000000;
				info->ulLinkQuality = pBssEntry->uLinkQuality;
				info->lRssi = pBssEntry->lRssi;

				uMaxLinkQuality = pBssEntry->uLinkQuality;
			}

			BOOL bIsConnected = FALSE;
			DWORD dwIndexOld = -1;
			if (pConnectInfo)
			{
				if (memcmp(pConnectInfo->wlanAssociationAttributes.dot11Bssid,
					pBssEntry->dot11Bssid,
					sizeof(DOT11_MAC_ADDRESS)) == 0)
				{
					bIsConnected = TRUE;

					if (info->bIsConnected)
					{
						DBG_TRACE("!!!find %hs connected!!!", info->szSSID);

						info->ulFreqIndex = pBssEntry->ulChCenterFrequency / 1000000;
						info->ulLinkQuality = pBssEntry->uLinkQuality;
						info->lRssi = pBssEntry->lRssi;

						info->ulTxRateMbps = pConnectInfo->wlanAssociationAttributes.ulTxRate / 1000;
						info->ulRxRateMbps = pConnectInfo->wlanAssociationAttributes.ulRxRate / 1000;
					}
					else
					{
						for (WifiInfo& wifi : m_vecAvailableWifi)
						{
							if (wifi.bIsConnected)   //current ap maybe a hidden network
							{
								ASSERT(pBssEntry->dot11Ssid.uSSIDLength == 0);

								DBG_TRACE("!!!find %hs already connected!!!", wifi.szSSID);

								wifi.nChannels = info->nChannels;
								wifi.nGeneration = info->nGeneration;
								wifi.nProtos = info->nProtos;
								strcpy_s(wifi.szProtos, info->szProtos);

								wifi.ulFreqIndex = pBssEntry->ulChCenterFrequency / 1000000;
								wifi.ulLinkQuality = pBssEntry->uLinkQuality;
								wifi.lRssi = pBssEntry->lRssi;

								wifi.ulTxRateMbps = pConnectInfo->wlanAssociationAttributes.ulTxRate / 1000;
								wifi.ulRxRateMbps = pConnectInfo->wlanAssociationAttributes.ulRxRate / 1000;

								dwIndexOld = wifi.index;

								bSkip = true;
								break;
							}
						}
					}
				}
			}

			//for (DWORD m = 0; m < pBssEntry->wlanRateSet.uRateSetLength; m++)
			//{
			//	if ((pBssEntry->wlanRateSet.usRateSet[m]) & 0x8000)
			//	{
			//		DBG_TRACE("\t\t\tBasic Rate(Mbps): %.1f", (pBssEntry->wlanRateSet.usRateSet[m] & 0x7fff) * 0.5);
			//	}
			//	else
			//	{
			//		DBG_TRACE("\t\t\tOther Rate(Mbps): %.1f", (pBssEntry->wlanRateSet.usRateSet[m] & 0x7fff) * 0.5);
			//	}
			//}

			WifiChannel channel = { 0 };
			channel.bIsConnected = bIsConnected;
			memcpy(channel.dot11Bssid, pBssEntry->dot11Bssid, 6);
			channel.dot11PhyType = pBssEntry->dot11BssPhyType;
			channel.ulLinkQuality = pBssEntry->uLinkQuality;
			channel.lRssi = pBssEntry->lRssi;
			channel.ulFreqIndex = pBssEntry->ulChCenterFrequency / 1000000;

			strcpy_s(channel.szProto, "WiFi ");
			switch (pBssEntry->dot11BssPhyType)
			{
			case dot11_phy_type_ofdm:	// = 4,   // 11a
				strcat_s(channel.szProto, "2");
				break;
			case dot11_phy_type_hrdsss:	// = 5,   // 11b
				strcat_s(channel.szProto, "1");
				break;
			case dot11_phy_type_erp:	// = 6,   // 11g
				strcat_s(channel.szProto, "3");
				break;
			case dot11_phy_type_ht:		// = 7,   // 11n
				strcat_s(channel.szProto, "4");
				break;
			case dot11_phy_type_vht:	// = 8,   // 11ac
				strcat_s(channel.szProto, "5");
				break;
			case dot11_phy_type_he:		// = 10,  // 11ax
				strcat_s(channel.szProto, "6");
				break;
			default:
				strcat_s(channel.szProto, "?");
				break;
			}

			vecChannel.push_back(channel);

			std::sort(vecChannel.begin(), vecChannel.end(), compareFuncChannel);
			if (bSkip)
			{
				m_mapChannels[dwIndexOld] = vecChannel;
			}
			else
			{
				m_mapChannels[index] = vecChannel;
			}
		}
	}
	if (pBssList)
	{
		WlanFreeMemory(pBssList);
		pBssList = NULL;
	}

	return bSkip;
}

DWORD CWifiMgr::getScore(const WifiInfo& info)
{
	DWORD dwScore = 0;

	dwScore += info.ulSignalStrength * 0.85;		//85%
	dwScore += info.bSecurityEnabled ? 5 : 0;		//5%
	dwScore += (info.ulFreqIndex == 2) ? 0 : 4;		//4%
	dwScore += info.nGeneration;					//6%

	return dwScore;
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

	//获取Wlan的网卡接口数据
	dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
	if (dwResult != ERROR_SUCCESS)
	{
		DBG_ERROR("WlanEnumInterfaces() fail: %d.", dwResult);
		return dwResult;
	}

	if (pIfList->dwNumberOfItems == 0)// 网卡数为0
	{
		DBG_INFO("no Wlan Device found");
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
DWORD CWifiMgr::Connect(WifiInfo info, const WCHAR* pProfileName)
{
	WLAN_CONNECTION_PARAMETERS wlanConnPara;
	memset(&wlanConnPara, 0, sizeof(wlanConnPara));

	DOT11_SSID ssid = { 0 };

	if (wcslen(pProfileName) > 0)
	{
		wlanConnPara.wlanConnectionMode = wlan_connection_mode_profile; //YES,WE CONNECT AP VIA THE PROFILE
		wlanConnPara.strProfile = pProfileName;                // set the profile name
		wlanConnPara.pDot11Ssid = NULL;                                 // SET SSID NULL
	}
	else
	{
		wlanConnPara.wlanConnectionMode = wlan_connection_mode_discovery_secure;
		wlanConnPara.strProfile = NULL;  

		memcpy(ssid.ucSSID, info.szSSID, strlen(info.szSSID));
		ssid.uSSIDLength = strlen(info.szSSID);
		wlanConnPara.pDot11Ssid = &ssid;
	}
	wlanConnPara.dot11BssType = info.dot11BssType;				//dot11_BSS_type_any,I do not need it this time.       
	//wlanConnPara.pDesiredBssidList = NULL;                          // the desired BSSID list is empty
	wlanConnPara.dwFlags = WLAN_CONNECTION_HIDDEN_NETWORK;          //it works on my WIN78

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
		DBG_INFO("WlanConnect() ok: %ws", util_string::utf8string2wstring(info.szSSID).c_str());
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
"<authentication>WPA2PSK</authentication>"\
"<encryption>AES</encryption>"\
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

std::string ssid2hex(char* ssid)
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
DWORD CWifiMgr::Connect2(WifiInfo info, std::string ssid, std::string pin, BOOL bAutoConnect)
{
	DWORD dwResult = 0;

	wchar_t wszProfileXml[1024] = { 0 };
	unsigned int    number;
	errno_t         err;

	err = rand_s(&number);

	std::wstring wstrProfile;
	std::wstring wstrSsid;
	std::string strHex;

	if (strlen(info.szSSID) == 0)
	{
		wstrProfile = util_string::utf8string2wstring(ssid);
		strHex = ssid2hex((char*)ssid.c_str());
	}
	else
	{
		wstrProfile = util_string::utf8string2wstring(std::string(info.szSSID));
		strHex = ssid2hex(info.szSSID);
	}
	wstrSsid = wstrProfile;

	int index = 2;
	while (isProfileNameExists(wstrProfile))
	{
		wstrProfile = wstrSsid + std::wstring(L" ") + std::to_wstring(index++);
	}

	swprintf_s(wszProfileXml,
		formatProfile,
		wstrProfile.c_str(),
		strHex.c_str(),   
//		wstrSsid.c_str(),   //中文名称热点不支持ssid
		bAutoConnect?"auto":"manual",
		pin.c_str(),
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

	WCHAR wszProfileName[MAX_PATH] = { 0 };
	swprintf_s(wszProfileName, L"%ws", wstrProfile.c_str());

	return Connect(info, wszProfileName);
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
"<connectionMode>manual</connectionMode>"\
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
DWORD CWifiMgr::Connect3(WifiInfo info)
{
	DWORD dwResult = 0;

	wchar_t wszProfileXml[1024] = { 0 };
	unsigned int    number;
	errno_t         err;

	err = rand_s(&number);

	std::wstring wstrProfile = util_string::utf8string2wstring(std::string(info.szSSID));
	std::wstring wstrSsid = wstrProfile;
	std::string strHex = ssid2hex(info.szSSID);

	int index = 2;
	while (isProfileNameExists(wstrProfile))
	{
		wstrProfile = wstrSsid + std::wstring(L" ") + std::to_wstring(index++);
	}

	swprintf_s(wszProfileXml,
		formatProfile2,
		wstrProfile.c_str(),
		strHex.c_str(),   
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

	return Connect(info, wszProfileName);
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
	DWORD dwResult = 0;

	for (const auto& info : m_vecAvailableWifi)
	{
		if (wcscmp(pwszProfileName, info.wszProfileName) == 0)
		{
			dwResult = WlanDeleteProfile(m_wlanHandle, &info.guidIf, info.wszProfileName, NULL);
			if (dwResult != ERROR_SUCCESS)
			{
				DBG_ERROR("WlanDeleteProfile() fail: %d", dwResult);
			}
			break;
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

VOID CWifiMgr::SetRadioState(BOOL bState)
{
	m_bRadioState = bState;
}

VOID CWifiMgr::SetLastConnected(DOT11_SSID ssid)
{
	memset(m_szLastConnSSID, 0, DOT11_SSID_MAX_LENGTH + 1);
	memcpy(m_szLastConnSSID, ssid.ucSSID, ssid.uSSIDLength);
}

VOID CWifiMgr::SetProfileAuto2Manual(CHAR* szSSID)
{
	DWORD dwResult = 0;

	for (auto& wifi : m_vecAvailableWifi)
	{
		if (strcmp(wifi.szSSID, szSSID) == 0)
		{
			if (!wifi.bAutoConnect)
			{
				return;
			}

			PWCHAR pXmlContent = NULL;
			dwResult = WlanGetProfile(m_wlanHandle,
				&wifi.guidIf,
				wifi.wszProfileName,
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