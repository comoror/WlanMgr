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
	DWORD	RegisteCallback(WLAN_NOTIFICATION_CALLBACK callbackfunc, bool bRegister);
	DWORD	Rescan();
	SIZE_T	RefreshAvailableWifi();
	bool	Reconnect(bool bConnectLastWifi);

	VOID	SetRadioState(bool bIsOn);
	bool	GetRadioState();
	VOID	SetLastConnected(DOT11_SSID ssid);
	VOID	SetLastDisConnected(DOT11_SSID ssid);

	VOID	UpdateWifiProfiles();   //not use
	bool	IsConnectedOK();	//not use
private:
	HANDLE	m_wlanHandle;
	std::vector<WifiInfo> m_vecCanConnectWifi;

	bool	m_bHasAutoWifi;			//Wifi列表有自动连接的热点
	bool	m_bIsConnected;			//当前网卡是否已经连接上
	bool	m_bRadioState;			//当前网卡开关状态
	CHAR	m_szLastConnSSID[DOT11_SSID_MAX_LENGTH];
	CHAR	m_szLastDisConnSSID[DOT11_SSID_MAX_LENGTH];

private:
	VOID	checkWifiRadioState();
	VOID	checkWifiNetworkWork();
	DWORD	connectWifi(WifiInfo info);
	DWORD	disConnectWifi();    //not use
};

