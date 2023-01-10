// WifiConnect.cpp : 此文件包含 "main" 函数。程序执行将在此处开始并结束。
//

#define _CRT_RAND_S

#include <stdlib.h>
#include <iostream>
#include <Windows.h>
#include <algorithm>
#include <vector>

#include <wlanapi.h>

#pragma comment(lib, "Wlanapi.lib")

#define LOG_TRACE(fmt, ...) printf("[%s](%d)" fmt "\n",__FUNCTION__, __LINE__, __VA_ARGS__)

const char* getAlgo(int index)
{
	switch (index)
	{
	case 0x01: return "DOT11_AUTH_ALGO_80211_OPEN = 1,	 ";
	case 0x02: return "DOT11_AUTH_ALGO_80211_SHARED_KEY = 2, ";
	case 0x03: return "DOT11_AUTH_ALGO_WPA = 3,			 ";
	case 0x04: return "DOT11_AUTH_ALGO_WPA_PSK = 4,		 ";
	case 0x05: return "DOT11_AUTH_ALGO_WPA_NONE = 5,     ";      // used in NatSTA only
	case 0x06: return "DOT11_AUTH_ALGO_RSNA = 6,		 ";
	case 0x07: return "DOT11_AUTH_ALGO_RSNA_PSK = 7,	 ";
	case 0x08: return "DOT11_AUTH_ALGO_WPA3 = 8,         ";  // means WPA3 Enterprise 192 bits
	case 0x09: return "DOT11_AUTH_ALGO_WPA3_SAE = 9,	 ";
	case 0x0a: return "DOT11_AUTH_ALGO_OWE = 10,		 ";
	case 0x0b: return "DOT11_AUTH_ALGO_WPA3_ENT = 11,	 ";
	default:
		return "others";
	}
};

const char* getCipher(int index)
{
	switch (index)
	{
	case 0x00: return "DOT11_CIPHER_ALGO_NONE,     ";
	case 0x01: return "DOT11_CIPHER_ALGO_WEP40	   ";
	case 0x02: return "DOT11_CIPHER_ALGO_TKIP	   ";
	case 0x04: return "DOT11_CIPHER_ALGO_CCMP      ";
	case 0x05: return "DOT11_CIPHER_ALGO_WEP104	   ";
	case 0x06: return "DOT11_CIPHER_ALGO_BIP       ";            // BIP-CMAC-128
	case 0x08: return "DOT11_CIPHER_ALGO_GCMP         ";             // GCMP-128
	case 0x09: return "DOT11_CIPHER_ALGO_GCMP_256     ";             // GCMP-256
	case 0x0a: return "DOT11_CIPHER_ALGO_CCMP_256     ";             // CCMP-256
	case 0x0b: return "DOT11_CIPHER_ALGO_BIP_GMAC_128 ";             // BIP-GMAC-128
	case 0x0c: return "DOT11_CIPHER_ALGO_BIP_GMAC_256 ";             // BIP-GMAC-256
	case 0x0d: return "DOT11_CIPHER_ALGO_BIP_CMAC_256 ";             // BIP-CMAC-256
	case 0x100: return "DOT11_CIPHER_ALGO_WPA_USE_GROUP";
	case 0x101: return "DOT11_CIPHER_ALGO_WEP		   ";
	default:
		return "others";
	}
}

typedef struct _WifiInfo
{
	DWORD	indexIf;
	GUID	guidIf;

	WCHAR	wszProfileName[WLAN_MAX_NAME_LENGTH];
	CHAR	szSSID[DOT11_SSID_MAX_LENGTH];
	BOOL	bIsConnected;
	BOOL	bAutoConnect;
	BOOL	bEverConnected;
	BOOL	bNetworkConnectable;
	BOOL	bSecurityEnabled;
	ULONG	ulSignalStrength;

	DOT11_BSS_TYPE			dot11BssType;
	DOT11_AUTH_ALGORITHM	dot11DefaultAuthAlgorithm;
	DOT11_CIPHER_ALGORITHM	dot11DefaultCipherAlgorithm;
}WifiInfo;

HANDLE	m_wlanHandle = NULL;
std::vector<WifiInfo> m_vecAvailableWifi;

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

SIZE_T GetAvailableWifi()
{
	DWORD dwResult = 0;
	PWLAN_INTERFACE_INFO_LIST pIfList = NULL;

	dwResult = WlanEnumInterfaces(m_wlanHandle, NULL, &pIfList);
	if (dwResult != ERROR_SUCCESS)
	{
		LOG_TRACE("WlanEnumInterfaces() fail: %d\n", dwResult);
		return 0;
	}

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

			LOG_TRACE("Interface: %d", i);

			for (DWORD j = 0; j < pBssList->dwNumberOfItems; j++)
			{
				pBssEntry = (WLAN_AVAILABLE_NETWORK*)&pBssList->Network[j];

				//获取SSID
				char ucSSID[DOT11_SSID_MAX_LENGTH] = { 0 };
				memcpy(ucSSID, pBssEntry->dot11Ssid.ucSSID, pBssEntry->dot11Ssid.uSSIDLength);
				//utf8ToUnicode(info.cstrSSID, ssid);

				bool bAlreadyExist = false;
				for (const WifiInfo& info : m_vecAvailableWifi)
				{
					if (strcmp(info.szSSID, ucSSID) == 0)
					{
						LOG_TRACE("Already Exist.");
						bAlreadyExist = TRUE;
					}
				}
				if (bAlreadyExist)
					continue;

				//LOG_TRACE("\tNetwork: %d\n", j);
				//LOG_TRACE("\tLength:%u, SSID: %s\n", pBssEntry->dot11Ssid.uSSIDLength, ucSSID);
				//LOG_TRACE("\twlanSignalQuality: %d\n", pBssEntry->wlanSignalQuality);
				//LOG_TRACE("\tConnected: %s\n", (pBssEntry->dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) ? "True" : "False");
				//LOG_TRACE("\tHas Profile: %s\n", (pBssEntry->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE) ? "True" : "False");
				//LOG_TRACE("\tConnectable: %s\n", (pBssEntry->bNetworkConnectable) ? "True" : "False");
				//LOG_TRACE("\tSecurityEnabled: %s\n", (pBssEntry->bSecurityEnabled) ? "True" : "False");

				//if (pBssEntry->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE)
				{
					WifiInfo info = { 0 };

					info.indexIf = i;
					info.guidIf = pIfInfo->InterfaceGuid;

					wcscpy_s(info.wszProfileName, pBssEntry->strProfileName);
					strcpy_s(info.szSSID, ucSSID);
					info.ulSignalStrength = pBssEntry->wlanSignalQuality;
					info.bIsConnected = (pBssEntry->dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) ? TRUE : FALSE;
					info.bEverConnected = (pBssEntry->dwFlags & WLAN_AVAILABLE_NETWORK_HAS_PROFILE) ? TRUE : FALSE;
					info.bNetworkConnectable = (pBssEntry->bNetworkConnectable) ? TRUE : FALSE;
					info.bSecurityEnabled = (pBssEntry->bSecurityEnabled) ? TRUE : FALSE;

					info.dot11BssType = pBssEntry->dot11BssType;
					info.dot11DefaultAuthAlgorithm = pBssEntry->dot11DefaultAuthAlgorithm;
					info.dot11DefaultCipherAlgorithm = pBssEntry->dot11DefaultCipherAlgorithm;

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

					m_vecAvailableWifi.push_back(info);
				}
			}

			WlanFreeMemory(pBssList);
			pBssList = NULL;
		}
	}

	WlanFreeMemory(pIfList);
	pIfList = NULL;

	std::sort(m_vecAvailableWifi.begin(), m_vecAvailableWifi.end(), compareFuncWifi);

	return m_vecAvailableWifi.size();
}

DWORD Rescan()
{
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

	return 0;
}

DWORD ConnectWifi(WifiInfo info, wchar_t* pProfileName)
{
	WLAN_CONNECTION_PARAMETERS wlanConnPara;
	wlanConnPara.wlanConnectionMode = wlan_connection_mode_profile; //YES,WE CONNECT AP VIA THE PROFILE
	wlanConnPara.strProfile = pProfileName;                // set the profile name
	wlanConnPara.pDot11Ssid = NULL;                                 // SET SSID NULL
	wlanConnPara.dot11BssType = info.dot11BssType;				//dot11_BSS_type_any,I do not need it this time.       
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

const wchar_t formatProfile[] =
L"<?xml version=\"1.0\"?>"\
"<WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\">"\
"<name>%hs</name>"\
"<SSIDConfig>"\
"<SSID>"\
"<name>%hs</name>"\
"</SSID>"\
"</SSIDConfig>"\
"<connectionType>ESS</connectionType>"\
"<connectionMode>auto</connectionMode>"\
"<autoSwitch>false</autoSwitch>"\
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
"<randomizationSeed>%d</randomizationSeed>"\
"</MacRandomization>"\
"</WLANProfile>"\
;

DWORD ConnectWifi2(WifiInfo info, std::string pin)
{
	DWORD dwResult = 0;

	wchar_t wszProfileXml[1024] = { 0 };
	unsigned int    number;
	errno_t         err;

	err = rand_s(&number);

	swprintf_s(wszProfileXml,
		formatProfile,
		info.szSSID,
		info.szSSID,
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
		LOG_TRACE("WlanSetProfile() fail: %d\n", dwResult);

		WCHAR bufReason[MAX_PATH] = { 0 };
		if (ERROR_SUCCESS == WlanReasonCodeToString(dwReasonCode, MAX_PATH, bufReason, NULL))
		{
			LOG_TRACE("dwReasonCode: %ws\n", bufReason);
		}
		return -1;
	}

	wchar_t wszProfileName[MAX_PATH] = { 0 };
	swprintf_s(wszProfileName, L"%hs", info.szSSID);

	return ConnectWifi(info, wszProfileName);
}

int main()
{
	setlocale(LC_ALL, "");

	DWORD dwResult = 0;
	DWORD dwClientVersion = 2;   //2：Client version for Windows Vista and Windows Server 2008
	DWORD dwCurVersion = 0;
	if ((dwResult = WlanOpenHandle(dwClientVersion, NULL, &dwCurVersion, &m_wlanHandle)) != ERROR_SUCCESS)
	{
		LOG_TRACE("WlanOpenHandle() fail: %d\n", dwResult);
		m_wlanHandle = NULL;
		return -1;
	}

	int index = 0;
	std::string pin;

	if (Rescan())
	{
		std::cout << "Rescan failed.\n";
		goto Exit;
	}

	std::cout << "Scanning.....\n";

	Sleep(4000);

	if (GetAvailableWifi())
	{
		std::cout << "Wifi list:\n";

		printf("%s\t%-20s %10s %10s %10s %10s %10s %10s %10s\n", 
			"Index", "SSID", "Connected", "Connectable", "Quality", "HasProfile", "Security", "AUTH", "CIPHER");

		DWORD count = 0;
		for (const WifiInfo& info : m_vecAvailableWifi)
		{
			printf("%d\t%-20s %10s %10s %10d %10s %10s %10d %10d\n", count++,
				info.szSSID, 
				info.bIsConnected ? "True" : "False",
				info.bNetworkConnectable ? "True" : "False",
				info.ulSignalStrength,
				info.bEverConnected ? "True" : "False",
				info.bSecurityEnabled ? "True" : "False",
				info.dot11DefaultAuthAlgorithm,
				info.dot11DefaultCipherAlgorithm);
		}
	}
	else
	{
		std::cout << "no available Wifi found.\n";
		goto Exit;
	}

Select:
	std::cout << "\nSelect Wifi to connect:";
    std::cin >> index;

	if (m_vecAvailableWifi[index].bIsConnected)
	{
		std::cout << "select Wifi is connected, please input again.\n";
		goto Select;
	}

	if (!m_vecAvailableWifi[index].bEverConnected)
	{
		std::cout << "please input password:";
		std::cin >> pin;

		printf("connecting to %s...\n", m_vecAvailableWifi[index].szSSID);

		if (ConnectWifi2(m_vecAvailableWifi[index], pin))
		{
			printf("connected fail\n");
		}
		else
		{
			printf("connected ok\n");
		}
	}
	else
	{
		printf("connecting to %s...\n", m_vecAvailableWifi[index].szSSID);

		if (ConnectWifi(m_vecAvailableWifi[index], m_vecAvailableWifi[index].wszProfileName))
		{
			printf("connected fail\n");
		}
		else
		{
			printf("connected ok\n");
		}
	}

Exit:
	m_vecAvailableWifi.clear();
	if (m_wlanHandle != NULL)
	{
		WlanCloseHandle(m_wlanHandle, NULL);
		m_wlanHandle = NULL;
	}

}
