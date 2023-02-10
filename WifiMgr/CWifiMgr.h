#pragma once

#include <wlanapi.h>
#include <vector>
#include <map>
#include <string>
#include <mutex>

typedef struct _WifiInfo
{
	DWORD	index;
	DWORD	indexIf;
	GUID	guidIf;
	DWORD	dwScore;

	WCHAR	wszProfileName[WLAN_MAX_NAME_LENGTH];
	CHAR	szSSID[DOT11_SSID_MAX_LENGTH + 1];
	BOOL	bIsConnected;
	BOOL	bAutoConnect;
	BOOL	bHasProfile;
	BOOL	bNetworkConnectable;
	BOOL	bSecurityEnabled;
	ULONG	ulSignalStrength;

	CHAR	szProtos[32];
	ULONG	nGeneration;
	ULONG	nProtos;

	ULONG	nChannels;
	ULONG	ulLinkQuality;
	LONG	lRssi;
	ULONG	ulFreqIndex;	//2 2.4G, 5 5G, 6  6G
	ULONG	ulTxRateMbps;
	ULONG	ulRxRateMbps;

	DOT11_BSS_TYPE			dot11BssType;
	DOT11_AUTH_ALGORITHM	dot11DefaultAuthAlgorithm;
	DOT11_CIPHER_ALGORITHM	dot11DefaultCipherAlgorithm;
}WifiInfo, *PWifiInfo;

typedef struct _WifiChannel
{
	BOOL	bIsConnected;
	CHAR	szProto[16];
	ULONG	ulLinkQuality;
	LONG	lRssi;
	ULONG	ulFreqIndex;	//2 2.4G, 5 5G, 6  6G

	DOT11_MAC_ADDRESS dot11Bssid;
	DOT11_PHY_TYPE dot11PhyType;
}WifiChannel, *PWifiChannel;

typedef struct _WifiProfile
{
	DWORD	indexIf;
	WCHAR	wszProfileName[WLAN_MAX_NAME_LENGTH];
}WifiProfile, *PWifiProfile;

enum class WIFI_STATUS
{
	initial,
	connecting,
	connected,
	connected_fail,
	disconnecting,
	disconnected,
};

typedef struct _ConnInfo
{
	GUID	guidInf;
	GUID	guidConn;
	DWORD	dwConnectivity;
}ConnInfo, * PConnInfo;

class CWifiMgr
{
public:
	static CWifiMgr& getInstance()
	{
		static CWifiMgr _singleInstance;
		return _singleInstance;
	}

private:
	CWifiMgr();
	~CWifiMgr();

public:
	DWORD	RegisteCallback(WLAN_NOTIFICATION_CALLBACK callbackfunc, bool bRegister, PVOID pContext);

	DWORD	CheckWlan();
	DWORD	Reset();
	DWORD	Rescan();
	DWORD	Connect(WifiInfo info, CONST WCHAR* pProfileName);
	DWORD	Connect2(WifiInfo info, std::string ssid, std::string pin, BOOL bAutoConnect = FALSE);
	DWORD	Connect3(WifiInfo info);
	DWORD	DisConnect(DWORD dwIndexIf = 0);
	DWORD   Forget(WCHAR* pwszProfileName);

	BOOL	GetRadioState();
	SIZE_T	UpdateAvailableWifi();
	VOID	UpdateCurrentWifiQuality(ULONG ulNewQuality);

	VOID	SetRadioState(BOOL bState);
	VOID	SetLastConnected(DOT11_SSID ssid);
	VOID	SetProfileAuto2Manual(CHAR*	szSSID);

	std::vector<WifiInfo>						GetAvailableWiFi();
	std::map<DWORD, std::vector<WifiChannel>>	GetWiFiChannels();

	bool	m_bHasAutoWifi;	
	bool	m_bIsConnected;	

	GUID	m_guidCurrentInf;
	GUID	m_guidCurrentConn;
	DWORD	m_dwConnectivity;
	CHAR	m_szLastConnSSID[DOT11_SSID_MAX_LENGTH + 1];

private:
	HANDLE	m_wlanHandle;
	BOOL	m_bRadioState;

	std::mutex					m_mtxVec;
	std::vector<WifiProfile>	m_vecProfiles;
	std::vector<WifiInfo>		m_vecAvailableWifi;
	std::map<DWORD, std::vector<WifiChannel>> m_mapChannels;

	BOOL	isConnected(DWORD dwIndexIf = 0);
	bool	isProfileNameExists(std::wstring wstrProfile);

	bool	getNetworkChannels(PWLAN_INTERFACE_INFO pIfInfo,
				PWLAN_AVAILABLE_NETWORK pNetwork,
				PWLAN_CONNECTION_ATTRIBUTES pConnectInfo,
				DWORD index,
				PWifiInfo info);
	DWORD	getScore(CONST WifiInfo& info);
};

