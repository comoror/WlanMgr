#pragma once

#include <wlanapi.h>
#include <vector>
#include <map>
#include <string>
#include <mutex>

#define FLAG_WIFI_0		0x00000001    //unknown
#define FLAG_WIFI_1 	0x00000002
#define FLAG_WIFI_2		0x00000004
#define FLAG_WIFI_3		0x00000008
#define FLAG_WIFI_4		0x00000010
#define FLAG_WIFI_5		0x00000020
#define FLAG_WIFI_6		0x00000040
#define FLAG_WIFI_7		0x00000080

typedef struct _WifiInfo
{
	DWORD	index;
	DWORD	indexIf;
	GUID	guidIf;
	DWORD	dwScore;
	BOOL	bIsCopy;

	std::string utf8ssid;
	BOOL	bIsConnected;
	BOOL	bHasProfile;
	INT		iAutoConnect;   //0 inital   1 manual   2 auto
	ULONG	ulSignalQuality;

	DWORD	dwProtoFlags;
	ULONG	nGeneration;
	ULONG	nProtos;

	ULONG	nChannels;
	ULONG	ulLinkQuality;
	LONG	lRssi;
	ULONG	ulFreqIndex;	//2 2.4G, 5 5G, 6  6G
	ULONG	ulTxRateMbps;
	ULONG	ulRxRateMbps;

	WLAN_AVAILABLE_NETWORK wlanNetwork;
}WifiInfo, *PWifiInfo;

typedef struct _WifiChannel
{
	BOOL	bIsConnected;
	DWORD	dwProtoFlags;
	ULONG	ulFreqIndex;	//2 2.4G, 5 5G, 6  6G

	WLAN_BSS_ENTRY wlanBssEntry;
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

	DWORD	OpenWlanHandle();
	DWORD	CheckWlanSvc();
	VOID	Reset();
	DWORD	Rescan();
	DWORD	ConnectByProfile(WifiInfo info, CONST WCHAR* pProfileName);
	DWORD	ConnectByPasscode(WifiInfo info, std::string ssid, std::string pin, BOOL bAutoConnect = TRUE);
	DWORD	ConnectOpenWifi(WifiInfo info, BOOL bAutoConnect = TRUE);
	DWORD	DisConnect(DWORD dwIndexIf = 0);
	DWORD   Forget(WCHAR* pwszProfileName);

	BOOL	GetRadioState();
	BOOL	GetWlanSvcState();
	int		GetConnectState();

	SIZE_T	UpdateAvailableWifi();
	VOID	UpdateCurrentWifiQuality(ULONG ulNewQuality);
	VOID	UpdateCurrentWifiConnect(DOT11_SSID dot11Ssid, WCHAR* pszProfileName);
	VOID	UpdateCurrentWifiDisConnect();
	VOID	UpdateConnectivity();

	VOID	SetRadioState(BOOL bState);
	VOID	SetLastConnected(DOT11_SSID ssid);
	VOID	SetProfileAuto2Manual(std::string utf8ssid);

	std::vector<WifiInfo>						GetAvailableWiFi();
	std::map<DWORD, std::vector<WifiChannel>>	GetWiFiChannels();

	bool	m_bHasAutoWifi;	
	bool	m_bIsConnected;	

	GUID	m_guidCurrentInf;
	GUID	m_guidCurrentConn;
	DWORD	m_dwConnectivity;
	DWORD	m_dwCurrentScore;

	std::string	m_strLastConnSSID;

private:
	HANDLE	m_wlanHandle;
	BOOL	m_bRadioState;
	BOOL	m_bWlanSvcState;
	int		m_iConnectState;	//0 disconnected,  1 connected with internet, 2 connecting, 3 connected no internet

	std::mutex					m_mtxVec;
	std::vector<WifiProfile>	m_vecProfiles;
	std::vector<WifiInfo>		m_vecAvailableWifi;
	std::map<DWORD, std::vector<WifiChannel>> m_mapChannels;

	BOOL	isConnected(DWORD dwIndexIf = 0);
	bool	isProfileNameExists(std::wstring wstrProfile);

	VOID	getNetworkChannels(GUID guidIf,
				PWLAN_AVAILABLE_NETWORK pNetwork,
				PWLAN_CONNECTION_ATTRIBUTES pConnectInfo,
				DWORD index,
				PWifiInfo info);
	DWORD	getScore(CONST WifiInfo& info);
	int		getConnectType(WCHAR* pszProfileName);

	PWLAN_CONNECTION_ATTRIBUTES getConnectionAttr();
};

