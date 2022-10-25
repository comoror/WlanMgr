#pragma once

#include <vector>

typedef struct _WifiInfo
{
	DWORD	indexIf;
	GUID	guidIf;

	WCHAR	wszProfileName[WLAN_MAX_NAME_LENGTH];
	CHAR	szSSID[DOT11_SSID_MAX_LENGTH];
	BOOL	bIsConnected;
	BOOL	bAutoConnect;
	//BOOL	bEverConnected;
	ULONG	ulSignalStrength;
}WifiInfo;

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
	VOID	InitCurrentStatus();
	DWORD	RegisteCallback(WLAN_NOTIFICATION_CALLBACK callbackfunc, bool bRegister);
	bool	Reconnect(bool bConnectLastWifi);
	VOID	UpdateWifiProfiles();
	VOID	SetRadioState(bool bIsOn);
	bool	GetRadioState();
	VOID	SetLastConnected(DOT11_SSID ssid);
	VOID	SetLastDisConnected(DOT11_SSID ssid);
	SIZE_T	RefreshAvailableWifi();
	DWORD	Rescan();
	bool	IsConnectedOK();
private:
	HANDLE	m_wlanHandle;
	//std::vector<WifiInfo> m_vecCanConnectWifi;
	std::vector<WifiInfo> m_vecCanConnectWifi;

	bool	m_bHasAutoWifi;			
	bool	m_bRadioState;			//true: ON			false: off
	bool	m_bWifiNetState;		//true: connected   false: disconnected
	bool	m_bIsConnectInternet;	//true: internet	false: no internet
	CHAR	m_szLastConnSSID[DOT11_SSID_MAX_LENGTH];
	CHAR	m_szLastDisConnSSID[DOT11_SSID_MAX_LENGTH];

private:
	VOID	checkWifiRadioState();
	VOID	checkWifiNetworkWork();
	DWORD	connectWifi(WifiInfo info);
};

