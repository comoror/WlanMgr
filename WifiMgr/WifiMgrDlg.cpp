
// WifiMgrDlg.cpp: 实现文件
//

#include "pch.h"
#include "framework.h"
#include "WifiMgr.h"
#include "WifiMgrDlg.h"
#include "afxdialogex.h"
#include "CWifiMgr.h"
#include "CNetMon.h"
#include "CWifiAuthDlg.h"

#include <thread>
#include <mutex>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// 添加MessageBoxTimeout支持
extern "C"
{
	int WINAPI MessageBoxTimeoutA(IN HWND hWnd, IN LPCSTR lpText, IN LPCSTR lpCaption, IN UINT uType, IN WORD wLanguageId, IN DWORD dwMilliseconds);
	int WINAPI MessageBoxTimeoutW(IN HWND hWnd, IN LPCWSTR lpText, IN LPCWSTR lpCaption, IN UINT uType, IN WORD wLanguageId, IN DWORD dwMilliseconds);
};
#ifdef UNICODE
#define MessageBoxTimeout MessageBoxTimeoutW
#else
#define MessageBoxTimeout MessageBoxTimeoutA
#endif

CWifiMgrDlg* CWifiMgrDlg::m_pThis = NULL;

static const char* notifyInfoACM[] = {
	"wlan_notification_acm_start						 ",
	"wlan_notification_acm_autoconf_enabled				 ",
	"wlan_notification_acm_autoconf_disabled			 ",
	"wlan_notification_acm_background_scan_enabled		 ",
	"wlan_notification_acm_background_scan_disabled		 ",
	"wlan_notification_acm_bss_type_change				 ",
	"wlan_notification_acm_power_setting_change			 ",
	"wlan_notification_acm_scan_complete				 ",
	"wlan_notification_acm_scan_fail					 ",
	"wlan_notification_acm_connection_start				 ",
	"wlan_notification_acm_connection_complete			 ",
	"wlan_notification_acm_connection_attempt_fail		 ",
	"wlan_notification_acm_filter_list_change			 ",
	"wlan_notification_acm_interface_arrival			 ",
	"wlan_notification_acm_interface_removal			 ",
	"wlan_notification_acm_profile_change				 ",
	"wlan_notification_acm_profile_name_change			 ",
	"wlan_notification_acm_profiles_exhausted			 ",
	"wlan_notification_acm_network_not_available		 ",
	"wlan_notification_acm_network_available			 ",
	"wlan_notification_acm_disconnecting				 ",
	"wlan_notification_acm_disconnected					 ",
	"wlan_notification_acm_adhoc_network_state_change	 ",
	"wlan_notification_acm_profile_unblocked			 ",
	"wlan_notification_acm_screen_power_change			 ",
	"wlan_notification_acm_profile_blocked				 ",
	"wlan_notification_acm_scan_list_refresh			 ",
	"wlan_notification_acm_operational_state_change		 ",
	"wlan_notification_acm_end							 ",
};

static const char* notifyInfoMSM[] = {
	"wlan_notification_msm_start						 ",
	"wlan_notification_msm_associating					 ",
	"wlan_notification_msm_associated					 ",
	"wlan_notification_msm_authenticating				 ",
	"wlan_notification_msm_connected					 ",
	"wlan_notification_msm_roaming_start				 ",
	"wlan_notification_msm_roaming_end					 ",
	"wlan_notification_msm_radio_state_change			 ",
	"wlan_notification_msm_signal_quality_change		 ",
	"wlan_notification_msm_disassociating				 ",
	"wlan_notification_msm_disconnected					 ",
	"wlan_notification_msm_peer_join					 ",
	"wlan_notification_msm_peer_leave					 ",
	"wlan_notification_msm_adapter_removal				 ",
	"wlan_notification_msm_adapter_operation_mode_change ",
	"wlan_notification_msm_link_degraded				 ",
	"wlan_notification_msm_link_improved				 ",
	"wlan_notification_msm_end							 ",
};

static const char* notifyInfoONEX[] = {
	"wlan_notification_onex_start						 ",
	"OneXNotificationTypeResultUpdate					 ",
	"OneXNotificationTypeAuthRestarted					 ",
	"OneXNotificationTypeEventInvalid				 ",
	"wlan_notification_onex_end					 ",
};

static const char* notifyInfoAuth[] = {
	"INVALID",
	"80211_OPEN", //1,
	"80211_SHARED_KEY", //2,
	"WPA", //3,
	"WPA_PSK", //4,
	"WPA_NONE", //5,               // used in NatSTA only
	"RSNA", //6,
	"RSNA_PSK", //7,
	"WPA3", //8,               // means WPA3 Enterprise 192 bits
	"WPA3_SAE", //9,
#if (NTDDI_VERSION >= NTDDI_WIN10_VB)
	"OWE", //10,
#endif
#if (NTDDI_VERSION >= NTDDI_WIN10_FE)
	"WPA3_ENT", //11,
#endif
};

std::mutex g_mtxDump;

static DWORD g_nRecoveryCount = 0;
static bool g_bWiFiRecovery = false;
static bool g_bDoingRecovery = false;
static std::vector<std::string> vecFailedWifi;

//0 用户手动断开或切换网络   
//1 WiFi自动断开   
//2 用户关闭了无线或打开飞行模式  
//3 用户禁用了网卡   
//4 刚开机或刚初始化
//5 连接WiFi失败
int			g_iCloseReason = 4;
WIFI_STATUS	g_wifiStatus = WIFI_STATUS::initial;

VOID WR_CheckInternet(GUID guidIf);
VOID WR_DoRecovery(int iReason);

static CNetMon& InstanceOfNetworkMonitor()
{
	static CNetMon instance;
	return instance;
}

void CWifiMgrDlg::OnNetConnChangeCallback(GUID connectionId, DWORD newConnectivity)
{
	std::thread t(&CWifiMgrDlg::Dump2, m_pThis, connectionId, newConnectivity);
	t.detach();
}


void CWifiMgrDlg::OnNotificationCallback(PVOID pNotifyData, PVOID pContext)
{
	PWLAN_NOTIFICATION_DATA data = (PWLAN_NOTIFICATION_DATA)pNotifyData;
	if (data == NULL)
	{
		return;
	}

	DWORD NotificationSource = data->NotificationSource;
	DWORD NotificationCode = data->NotificationCode;

	CWifiMgrDlg* pThis = (CWifiMgrDlg*)pContext;
	PVOID pData = NULL;
	if ((data->pData != NULL) && (data->dwDataSize > 0))
	{
		pData = (PVOID)malloc(data->dwDataSize);
		if (pData)
		{
			memcpy(pData, data->pData, data->dwDataSize);
		}
	}
	std::thread t(&CWifiMgrDlg::Dump, pThis, NotificationSource, NotificationCode, pData);
	t.detach();

	if (NotificationSource == WLAN_NOTIFICATION_SOURCE_ACM)
	{
		if (NotificationCode <= wlan_notification_acm_end)
		{
			DBG_INFO("WLAN_NOTIFICATION_SOURCE_ACM: %hs", notifyInfoACM[NotificationCode]);
		}
		else
		{
			DBG_INFO("WLAN_NOTIFICATION_SOURCE_ACM: %d", NotificationCode);
		}

		switch (NotificationCode)
		{
		case wlan_notification_acm_disconnecting:
		{
			g_wifiStatus = WIFI_STATUS::disconnecting;
		}
		break;

		case wlan_notification_acm_disconnected:
		{
			if (CWifiMgr::getInstance().GetRadioState())
			{
				if (g_wifiStatus == WIFI_STATUS::disconnecting)
				{
					//1、用户切换Wifi或手动断开Wifi
					DBG_INFO("--------手动切换Wifi或手动断开Wifi-----------");
					g_iCloseReason = 0;
				}
				else
				{
					//2、Wifi自动断开（原Wifi信号消失）
					DBG_INFO("--------自动断开Wifi-----------");
					g_iCloseReason = 1;

					if (g_bWiFiRecovery)
					{
						//do a scan immediately for reconnect
						//std::thread([] {	CWifiMgr::getInstance().Rescan();	}).detach();
						std::thread([] {
							WR_DoRecovery(g_iCloseReason);
							}).detach();
					}
				}
			}
			else
			{
				DBG_INFO("--------用户关闭了无线或打开了飞行模式-----------");
				g_iCloseReason = 2;
			}

			g_wifiStatus = WIFI_STATUS::disconnected;

			std::thread([] {	CWifiMgrDlg::Dump3(FALSE, g_iCloseReason);	}).detach();
		}
		break;
		case wlan_notification_acm_connection_start:
		{
			g_wifiStatus = WIFI_STATUS::connecting;
		}
		break;
		case wlan_notification_acm_connection_complete:
		{
			PWLAN_CONNECTION_NOTIFICATION_DATA pConnData = (PWLAN_CONNECTION_NOTIFICATION_DATA)data->pData;

			if (pConnData)
			{
				CWifiMgr::getInstance().SetLastConnected(pConnData->dot11Ssid);
			}

			if (pConnData && pConnData->wlanReasonCode == WLAN_REASON_CODE_SUCCESS)
			{
				g_wifiStatus = WIFI_STATUS::connected;

				//check internet
				GUID guidIf = data->InterfaceGuid;
				std::thread([guidIf]() {
					WR_CheckInternet(guidIf);
					}).detach();

					if (g_bDoingRecovery)
					{
						//recovery count increase
						g_nRecoveryCount++;
					}

					g_bDoingRecovery = false;
					g_iCloseReason = 0;
					vecFailedWifi.clear();
			}
			else
			{
				g_wifiStatus = WIFI_STATUS::connected_fail;

				if (g_bDoingRecovery)
				{
					vecFailedWifi.push_back(std::string(CWifiMgr::getInstance().m_szLastConnSSID));
					g_iCloseReason = 5;
				}
			}

			std::thread t(&CWifiMgrDlg::RefreshUI, pThis);
			t.detach();
		}
		break;

		case wlan_notification_acm_scan_complete:    //available network enumeration may be incorrect
		{
		}
		break;
		case wlan_notification_acm_scan_list_refresh:
		{
			std::thread t(&CWifiMgrDlg::RefreshUI, pThis);
			t.detach();
		}
		break;

		case wlan_notification_acm_interface_arrival:
		{
			if (g_bWiFiRecovery)
			{
				//scan immediately
				std::thread([] {	CWifiMgr::getInstance().Rescan();	}).detach();
			}
		}
		break;

		case wlan_notification_acm_interface_removal:
		{
			if (CWifiMgr::getInstance().m_bIsConnected)
			{
				g_iCloseReason = 3;
				std::thread([] {	CWifiMgrDlg::Dump3(FALSE, g_iCloseReason);	}).detach();
			}

			CWifiMgr::getInstance().SetRadioState(FALSE);
		}
		break;

		//case wlan_notification_acm_profile_change:
		//{
		//  //pConnData is NULL
		//	PWLAN_CONNECTION_NOTIFICATION_DATA pConnData = (PWLAN_CONNECTION_NOTIFICATION_DATA)data->pData;
		// 
		//	std::thread t(&CWifiMgrDlg::RefreshUI, pThis);
		//	t.detach();
		//}

		default:
			break;
		}
	}
	else if (NotificationSource == WLAN_NOTIFICATION_SOURCE_MSM)
	{
		if (NotificationCode <= wlan_notification_msm_end)
		{
			DBG_INFO("WLAN_NOTIFICATION_SOURCE_MSM: %hs", notifyInfoMSM[NotificationCode]);
		}
		else
		{
			//Windows 10 22H2 会出现NotificationCode = 59
			DBG_INFO("WLAN_NOTIFICATION_SOURCE_MSM: %d", NotificationCode);
		}

		if (NotificationCode == wlan_notification_msm_radio_state_change)
		{
			PWLAN_PHY_RADIO_STATE pRadioState = (PWLAN_PHY_RADIO_STATE)data->pData;
			if (pRadioState && (pRadioState->dot11HardwareRadioState == dot11_radio_state_on) &&
				(pRadioState->dot11SoftwareRadioState == dot11_radio_state_on))
			{
				CWifiMgr::getInstance().SetRadioState(TRUE);
			}
			else
			{
				CWifiMgr::getInstance().SetRadioState(FALSE);

				std::thread t(&CWifiMgrDlg::RefreshUI, pThis);
				t.detach();
			}
		}
		else if (NotificationCode == wlan_notification_msm_signal_quality_change)
		{
			//ULONG newQuality = *(ULONG*)(pData);

			//CWifiMgr::getInstance().UpdateCurrentWifiQuality(newQuality);
		}

	}
	else if (NotificationSource == WLAN_NOTIFICATION_SOURCE_ONEX)
	{
	if ((NotificationCode <= 3) && (NotificationCode >= 1))
	{
		DBG_INFO("WLAN_NOTIFICATION_SOURCE_ONEX: %hs", notifyInfoONEX[NotificationCode]);
	}
	else
	{
		DBG_INFO("WLAN_NOTIFICATION_SOURCE_ONEX: %d", NotificationCode);
	}
	}
	else
	{
	DBG_INFO("source: 0x%08X", NotificationSource);
	}
}

void CWifiMgrDlg::Dump(CWifiMgrDlg* pThis, DWORD NotificationSource, DWORD NotificationCode, PVOID pData)
{
	SYSTEMTIME ct;
	GetLocalTime(&ct);

	g_mtxDump.lock();
	pThis->WriteLog(ct, NotificationSource, NotificationCode, pData);
	g_mtxDump.unlock();
}

void CWifiMgrDlg::Dump2(CWifiMgrDlg* pThis, GUID connectionId, DWORD newConnectivity)
{
	std::thread([=] {
		if (connectionId == CWifiMgr::getInstance().m_guidCurrentConn)
		{
			CWifiMgr::getInstance().m_dwConnectivity = newConnectivity;
			CWifiMgr::getInstance().m_bIsConnected = (newConnectivity == 0) ? FALSE : TRUE;
		}
		}).detach();

		SYSTEMTIME ct;
		GetLocalTime(&ct);

		g_mtxDump.lock();
		m_pThis->WriteLog2(ct, connectionId, newConnectivity);
		g_mtxDump.unlock();
}

void CWifiMgrDlg::Dump3(BOOL bIsRecovery, int iStepOrReason)
{
	SYSTEMTIME ct;
	GetLocalTime(&ct);

	g_mtxDump.lock();
	m_pThis->WriteLog3(ct, bIsRecovery, iStepOrReason);
	g_mtxDump.unlock();
}

GUID WR_GetConnectionGUID(GUID guidIf)
{
	HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED | COINIT_DISABLE_OLE1DDE);
	if (FAILED(hr))
	{
		DBG_ERROR("CoInitializeEx fail: 0x%08x", hr);
		return GUID_NULL;
	}
	CComPtr<INetworkListManager> _pNLM = NULL;
	CComPtr<IEnumNetworkConnections> _pNetworkConns = NULL;
	GUID guidConn = GUID_NULL;

	do
	{
		hr = CoCreateInstance(CLSID_NetworkListManager, NULL, CLSCTX_ALL, IID_INetworkListManager, (LPVOID*)&_pNLM);
		if (FAILED(hr))
		{
			DBG_ERROR("CoCreateInstance fail: 0x%08x", hr);
			break;
		}

		hr = _pNLM->GetNetworkConnections(&_pNetworkConns);
		if (FAILED(hr))
		{
			break;
		}

		ULONG count = 0;
		while (1)
		{
			CComPtr<INetworkConnection> _pNetworkConn = NULL;
			hr = _pNetworkConns->Next(1, &_pNetworkConn, &count);
			if (hr != S_OK)
			{
				break;
			}

			GUID infGUID;
			hr = _pNetworkConn->GetAdapterId(&infGUID);
			if (hr == S_OK && infGUID == guidIf)
			{
				hr = _pNetworkConn->GetConnectionId(&guidConn);
				if (hr == S_OK)
				{
					DBG_INFO("ConnectionId: %hs\n", util_string::guid_to_string(guidConn).c_str());
				}
			}
		}

	} while (FALSE);

	if (_pNetworkConns)
	{
		_pNetworkConns.Release();
		_pNetworkConns = NULL;
	}

	if (_pNLM)
	{
		_pNLM.Release();
		_pNLM = NULL;
	}

	CoUninitialize();		//COM清理，必须

	return guidConn;
}

ConnInfo WR_GetConnInfo(GUID guidIf)
{
	ConnInfo info = { 0 };
	info.guidInf = guidIf;

	HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED | COINIT_DISABLE_OLE1DDE);
	if (FAILED(hr))
	{
		DBG_ERROR("CoInitializeEx fail: 0x%08x", hr);
		return info;
	}
	CComPtr<INetworkListManager> _pNLM = NULL;
	CComPtr<IEnumNetworkConnections> _pNetworkConns = NULL;
	NLM_CONNECTIVITY connectivity = NLM_CONNECTIVITY::NLM_CONNECTIVITY_DISCONNECTED;
	GUID	guidConn = GUID_NULL;
	do
	{
		hr = CoCreateInstance(CLSID_NetworkListManager, NULL, CLSCTX_ALL, IID_INetworkListManager, (LPVOID*)&_pNLM);
		if (FAILED(hr))
		{
			DBG_ERROR("CoCreateInstance fail: 0x%08x", hr);
			break;
		}

		hr = _pNLM->GetNetworkConnections(&_pNetworkConns);
		if (FAILED(hr))
		{
			break;
		}

		ULONG count = 0;
		while (1)
		{
			CComPtr<INetworkConnection> _pNetworkConn = NULL;
			hr = _pNetworkConns->Next(1, &_pNetworkConn, &count);
			if (hr != S_OK)
			{
				break;
			}

			GUID infGUID;
			hr = _pNetworkConn->GetAdapterId(&infGUID);
			if (hr == S_OK && infGUID == guidIf)
			{
				hr = _pNetworkConn->GetConnectivity(&connectivity);
				if (hr == S_OK)
				{
					DBG_INFO("Connectivity: %d", connectivity);
				}

				hr = _pNetworkConn->GetConnectionId(&guidConn);
				if (hr == S_OK)
				{
					DBG_INFO("ConnectionId: %hs\n", util_string::guid_to_string(guidConn).c_str());
				}
			}
		}

	} while (FALSE);

	if (_pNetworkConns)
	{
		_pNetworkConns.Release();
		_pNetworkConns = NULL;
	}

	if (_pNLM)
	{
		_pNLM.Release();
		_pNLM = NULL;
	}

	CoUninitialize();		//COM清理，必须

	info.dwConnectivity = connectivity;
	info.guidConn = guidConn;

	return info;
}

VOID WR_CheckInternet(GUID guidIf)
{
	DWORD count = 0;
	if (guidIf == CWifiMgr::getInstance().m_guidCurrentInf)
	{
		do
		{
			ConnInfo info = WR_GetConnInfo(guidIf);
			CWifiMgr::getInstance().m_dwConnectivity = info.dwConnectivity;
			CWifiMgr::getInstance().m_guidCurrentConn = info.guidConn;

			if ((CWifiMgr::getInstance().m_dwConnectivity & NLM_CONNECTIVITY::NLM_CONNECTIVITY_IPV4_INTERNET) ||
				(CWifiMgr::getInstance().m_dwConnectivity & NLM_CONNECTIVITY::NLM_CONNECTIVITY_IPV6_INTERNET))
			{
				DBG_INFO("interface guid %hs has internet", util_string::guid_to_string(guidIf).c_str());
			}
			else
			{
				DBG_INFO("interface guid %hs has no internet", util_string::guid_to_string(guidIf).c_str());
			}
			Sleep(1000);

		} while (count++ < 6);

	}
}

//0		开始执行恢复   
//1		已连接或正在连接，退出   
//2		有自动连接WiFi，退出
//3		重连上次连接WiFi成功
//4		重连上次连接WiFi失败
//5		重连评分最好WiFi成功
//6		重连评分最好WiFi失败

VOID WR_DoRecovery(int iReason)
{
	if (!iReason)
	{
		DBG_INFO("wifi is disconnected by user, no need to manual connect");
		return;
	}

	std::thread([] {	CWifiMgrDlg::Dump3(TRUE, 0);	}).detach();

	//0、如果正在连接或者已经连接，不再尝试连接
	if (g_wifiStatus == WIFI_STATUS::connecting || g_wifiStatus == WIFI_STATUS::connected)
	{
		DBG_INFO("wifi is connecting or connected, quit recovery");
		std::thread([] {	CWifiMgrDlg::Dump3(TRUE, 1);	}).detach();
		return;
	}

	////1、是否有自动连接的WiFi，如果有，由系统连接
	//if (CWifiMgr::getInstance().m_bHasAutoWifi)
	//{
	//	DBG_INFO("has auto connect wifi, quit recovery");
	//	std::thread([] {
	//		CWifiMgrDlg::Dump3(TRUE, 2);
	//		}).detach();
	//		return;
	//}

	g_bDoingRecovery = true;

	std::vector<WifiInfo> vecWifis = CWifiMgr::getInstance().GetAvailableWiFi();

	if (iReason == 1)   //自动断开，不连上次WiFi，连接信号最好的WiFi
	{
		DBG_INFO("m_szLastConnSSID: %hs", CWifiMgr::getInstance().m_szLastConnSSID);

		for (const auto& info : vecWifis)
		{
			if (info.bHasProfile)
			{
				if (strcmp(info.szSSID, CWifiMgr::getInstance().m_szLastConnSSID) == 0)
				{
					continue;
				}
				if (!CWifiMgr::getInstance().Connect(info, info.wszProfileName))
				{
					std::thread([] {	CWifiMgrDlg::Dump3(TRUE, 5);	}).detach();
					DBG_INFO("=====重连成功====");
					return;
				}
			}
		}
	}
	else if (iReason == 5)   //连接WiFi失败，换其他
	{
		for (const auto& info : vecWifis)
		{
			if (info.bHasProfile)
			{
				bool bSkip = false;
				for (const auto& failedwifi : vecFailedWifi)
				{
					if (failedwifi.compare(info.szSSID) == 0)
					{
						bSkip = true;
						break;
					}
				}
				if (bSkip)
					continue;

				if (!CWifiMgr::getInstance().Connect(info, info.wszProfileName))
				{
					std::thread([] {	CWifiMgrDlg::Dump3(TRUE, 5);	}).detach();
					DBG_INFO("=====重连成功====");
					return;
				}
			}
		}
	}
	else  //其他情况，先连接上次WiFi
	{
		for (const auto& info : vecWifis)
		{
			DBG_INFO("m_szLastConnSSID: %hs", CWifiMgr::getInstance().m_szLastConnSSID);

			if (strcmp(info.szSSID, CWifiMgr::getInstance().m_szLastConnSSID) == 0)
			{
				DBG_INFO("find last connect WiFi: %d", info.index);
				if (!CWifiMgr::getInstance().Connect(info, info.wszProfileName))
				{
					std::thread([] {	CWifiMgrDlg::Dump3(TRUE, 3);	}).detach();
					DBG_INFO("=====重连上次热点成功====");
					return;
				}
				else
				{
					DBG_INFO("=====重连上次热点失败====");
					std::thread([] {	CWifiMgrDlg::Dump3(TRUE, 4);	}).detach();
				}
				break;
			}
		}
	}

	//3、如果连接上一次WiFi失败，尝试

	std::thread([] {	CWifiMgrDlg::Dump3(TRUE, 6);	}).detach();
	DBG_INFO("=====重连失败====");
}

void CWifiMgrDlg::RefreshUI(CWifiMgrDlg* pThis)
{
	CWifiMgr::getInstance().UpdateAvailableWifi();

	if (g_bWiFiRecovery)
	{
		//已连接，就不执行恢复
		if (CWifiMgr::getInstance().m_bIsConnected)
		{
			DBG_INFO("wifi is connected, no need to manual connect");
		}
		else
		{
			std::thread([] {
				WR_DoRecovery(g_iCloseReason);
				}).detach();
		}
	}

	pThis->RefreshWifiList();
}

// 用于应用程序“关于”菜单项的 CAboutDlg 对话框

class CAboutDlg : public CDialogEx
{
public:
	CAboutDlg();

// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_ABOUTBOX };
#endif

	protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持

// 实现
protected:
	DECLARE_MESSAGE_MAP()
};

CAboutDlg::CAboutDlg() : CDialogEx(IDD_ABOUTBOX)
{
}

void CAboutDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
END_MESSAGE_MAP()


// CWifiMgrDlg 对话框



CWifiMgrDlg::CWifiMgrDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_WIFIMGR_DIALOG, pParent),
	m_pDlgChannel(NULL),
	m_bRecovery(FALSE),
	m_bCheckAutoScroll(TRUE),
	m_bRefreshBySig(TRUE)
{
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
	m_hAccel = ::LoadAccelerators(AfxGetInstanceHandle(), MAKEINTRESOURCE(IDR_ACCELERATOR1));
	m_menuListLog.LoadMenu(IDR_MENU_LOG);
	m_popMenu = m_menuListLog.GetSubMenu(0);

	m_pThis = this;
}

void CWifiMgrDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_LIST2, m_listWifi);
	DDX_Control(pDX, IDC_LIST1, m_listLog);
	DDX_Check(pDX, IDC_CHECK_RECOVERY, m_bRecovery);
}

BEGIN_MESSAGE_MAP(CWifiMgrDlg, CDialogEx)
	ON_WM_SYSCOMMAND()
	ON_WM_PAINT()
	ON_WM_QUERYDRAGICON()
	ON_BN_CLICKED(IDC_BUTTON_REFRESH, &CWifiMgrDlg::OnBnClickedButtonRefresh)
	ON_BN_CLICKED(IDC_BUTTON_CONNECT, &CWifiMgrDlg::OnBnClickedButtonConnect)
	ON_BN_CLICKED(IDC_BUTTON_FORGET, &CWifiMgrDlg::OnBnClickedButtonForget)
	ON_BN_CLICKED(IDC_BUTTON_DISCONNECT, &CWifiMgrDlg::OnBnClickedButtonDisconnect)
	ON_NOTIFY(NM_CUSTOMDRAW, IDC_LIST2, &CWifiMgrDlg::OnNMCustomdrawList2)
	ON_NOTIFY(LVN_ITEMCHANGED, IDC_LIST2, &CWifiMgrDlg::OnLvnItemchangedList2)
	ON_BN_CLICKED(IDC_BUTTON_CHANNEL, &CWifiMgrDlg::OnBnClickedButtonChannel)
	ON_NOTIFY(NM_DBLCLK, IDC_LIST2, &CWifiMgrDlg::OnNMDblclkList2)
	ON_BN_CLICKED(IDC_CHECK_RECOVERY, &CWifiMgrDlg::OnBnClickedCheckRecovery)
	ON_NOTIFY(NM_RCLICK, IDC_LIST1, &CWifiMgrDlg::OnNMRClickList1)
	ON_COMMAND(ID_LOG_AUTOSCROLL, &CWifiMgrDlg::OnLogAutoScroll)
	ON_COMMAND(ID_LOG_CLEAR, &CWifiMgrDlg::OnLogClear)
	ON_COMMAND(ID_LOG_SAVE, &CWifiMgrDlg::OnLogSave)
	ON_COMMAND(ID_ACCELERATOR32778, &CWifiMgrDlg::OnAcceleratorCtrlX)
	ON_WM_TIMER()
	ON_COMMAND(ID_LOG_BY_SIG, &CWifiMgrDlg::OnLogRefreshBySig)
END_MESSAGE_MAP()


// CWifiMgrDlg 消息处理程序

BOOL CWifiMgrDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	// 将“关于...”菜单项添加到系统菜单中。

	// IDM_ABOUTBOX 必须在系统命令范围内。
	ASSERT((IDM_ABOUTBOX & 0xFFF0) == IDM_ABOUTBOX);
	ASSERT(IDM_ABOUTBOX < 0xF000);

	CMenu* pSysMenu = GetSystemMenu(FALSE);
	if (pSysMenu != nullptr)
	{
		BOOL bNameValid;
		CString strAboutMenu;
		bNameValid = strAboutMenu.LoadString(IDS_ABOUTBOX);
		ASSERT(bNameValid);
		if (!strAboutMenu.IsEmpty())
		{
			pSysMenu->AppendMenu(MF_SEPARATOR);
			pSysMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, strAboutMenu);
		}
	}

	// 设置此对话框的图标。  当应用程序主窗口不是对话框时，框架将自动
	//  执行此操作
	SetIcon(m_hIcon, TRUE);			// 设置大图标
	SetIcon(m_hIcon, FALSE);		// 设置小图标

	// TODO: 在此添加额外的初始化代码
	m_listWifi.SetExtendedStyle(m_listWifi.GetExtendedStyle() | LVS_EX_GRIDLINES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
	int i = 0;
	m_listWifi.InsertColumn(i++, L"序号", LVCFMT_CENTER, 80);
	m_listWifi.InsertColumn(i++, L"SSID", LVCFMT_LEFT, 200);
	m_listWifi.InsertColumn(i++, L"HasProfile", LVCFMT_CENTER, 110);
	m_listWifi.InsertColumn(i++, L"配置文件", LVCFMT_LEFT, 200);
	m_listWifi.InsertColumn(i++, L"连接状态", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"发送速率", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"接收速率", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"自动连接", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"有密码", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"认证算法", LVCFMT_CENTER, 150);
	m_listWifi.InsertColumn(i++, L"加密算法", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"协议数", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"协议支持", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"信道数", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"信号质量", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"连接质量", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"强度", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"频段", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"评分", LVCFMT_CENTER, 100);

	m_listLog.SetExtendedStyle(m_listLog.GetExtendedStyle() | LVS_EX_GRIDLINES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
	i = 0;
	m_listLog.InsertColumn(i++, L"Time", LVCFMT_LEFT, 150);
	m_listLog.InsertColumn(i++, L"Source", LVCFMT_LEFT, 400);
	m_listLog.InsertColumn(i++, L"Event/connectionId", LVCFMT_LEFT, 500);
	m_listLog.InsertColumn(i++, L"SSID", LVCFMT_LEFT, 150);
	m_listLog.InsertColumn(i++, L"ReasonCode", LVCFMT_LEFT, 150);
	m_listLog.InsertColumn(i++, L"Reason/Information", LVCFMT_LEFT, 600);

	//start monitor Wifi status
	CWifiMgr::getInstance().RegisteCallback((WLAN_NOTIFICATION_CALLBACK)OnNotificationCallback, true, this);

	InstanceOfNetworkMonitor().RegisteCallback((NETCONN_CHANGE_CALLBACK)OnNetConnChangeCallback);

	m_pDlgChannel = new CChannelDlg();
	m_pDlgChannel->Create(IDD_DIALOG_CHANNEL, this);

	SetTimer(1, 1000, NULL);

	return TRUE;  // 除非将焦点设置到控件，否则返回 TRUE
}

void CWifiMgrDlg::OnSysCommand(UINT nID, LPARAM lParam)
{
	if ((nID & 0xFFF0) == IDM_ABOUTBOX)
	{
		CAboutDlg dlgAbout;
		dlgAbout.DoModal();
	}
	else
	{
		CDialogEx::OnSysCommand(nID, lParam);
	}
}

// 如果向对话框添加最小化按钮，则需要下面的代码
//  来绘制该图标。  对于使用文档/视图模型的 MFC 应用程序，
//  这将由框架自动完成。

void CWifiMgrDlg::OnPaint()
{
	if (IsIconic())
	{
		CPaintDC dc(this); // 用于绘制的设备上下文

		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

		// 使图标在工作区矩形中居中
		int cxIcon = GetSystemMetrics(SM_CXICON);
		int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		int x = (rect.Width() - cxIcon + 1) / 2;
		int y = (rect.Height() - cyIcon + 1) / 2;

		// 绘制图标
		dc.DrawIcon(x, y, m_hIcon);
	}
	else
	{
		CDialogEx::OnPaint();
	}
}

//当用户拖动最小化窗口时系统调用此函数取得光标
//显示。
HCURSOR CWifiMgrDlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}



void CWifiMgrDlg::OnBnClickedButtonRefresh()
{
	// TODO: 在此添加控件通知处理程序代码
	if (CWifiMgr::getInstance().Rescan())
	{
		MessageBox(_T("刷新失败！"), _T("无线管理"));
	}
	else
	{
		//MessageBox(_T("刷新成功，请等待列表刷新..."));
		MessageBoxTimeout(this->m_hWnd, _T("正在刷新列表..."), _T("请等待..."), MB_OK, 0, 1000);
	}
}


void CWifiMgrDlg::OnBnClickedButtonConnect()
{
	// TODO: 在此添加控件通知处理程序代码
	int index = m_listWifi.GetSelectionMark();
	if (index == -1)
	{
		MessageBox(_T("未选中任何行"), _T("无线管理"));
		return;
	}
	
	std::vector<WifiInfo> vecWifis = CWifiMgr::getInstance().GetAvailableWiFi();

	WifiInfo info = vecWifis[index];

	//if (info.bIsConnected)
	//{
	//	MessageBox(_T("选中Wifi已连接"), _T("无线管理"));
	//	return;
	//}

	if ((!info.bHasProfile))
	{
		if (info.bSecurityEnabled)
		{
			if (info.dot11DefaultAuthAlgorithm == 6)
			{
				MessageBox(_T("选中Wifi认证方法不支持，请使用操作系统连接或联系IT管理员"), _T("无线管理"));
				return;
			}

			CWifiAuthDlg dlg;

			if (strlen(info.szSSID) > 0)
			{
				dlg.m_strSSID.Format(_T("%ws"), util_string::utf8string2wstring(std::string(info.szSSID)).c_str());
			}
			else
			{
				dlg.m_strSSID = _T("");
			}

			if (dlg.DoModal() != IDOK)
			{
				return;
			}

			std::string ssid = util_string::wstring2utf8string(dlg.m_strSSID.GetBuffer());
			dlg.m_strSSID.ReleaseBuffer();
			std::string pin = util_string::wstring2utf8string(dlg.m_strPin.GetBuffer());
			dlg.m_strPin.ReleaseBuffer();

			if (CWifiMgr::getInstance().Connect2(info, ssid, pin, dlg.m_bAutoConn))
			{
				MessageBox(_T("操作失败！"), _T("无线管理"));
			}
			else
			{
				MessageBoxTimeout(this->m_hWnd, _T("操作成功，请等待连接结果..."), _T("请等待..."), MB_OK, 0, 1000);
			}
		}
		else
		{
			if (CWifiMgr::getInstance().Connect3(info))
			{
				MessageBox(_T("操作失败！"), _T("无线管理"));
			}
			else
			{
				MessageBoxTimeout(this->m_hWnd, _T("操作成功，请等待连接结果..."), _T("请等待..."), MB_OK, 0, 1000);
			}
		}
	}
	else
	{
		if (CWifiMgr::getInstance().Connect(info, info.wszProfileName))
		{
			MessageBox(_T("操作失败！"), _T("无线管理"));
		}
		else
		{
			MessageBoxTimeout(this->m_hWnd, _T("操作成功，请等待连接结果..."), _T("请等待..."), MB_OK, 0, 1000);
		}
	}
}


void CWifiMgrDlg::OnBnClickedButtonForget()
{
	// TODO: 在此添加控件通知处理程序代码
	int index = m_listWifi.GetSelectionMark();
	if (index == -1)
	{
		MessageBox(_T("未选中任何行"), _T("无线管理"));
		return;
	}

	std::vector<WifiInfo> vecWifis = CWifiMgr::getInstance().GetAvailableWiFi();

	WifiInfo info = vecWifis[index];

	if (!info.bHasProfile)
	{
		MessageBox(_T("选中Wifi未曾连接过"), _T("无线管理"));
		return;
	}

	if (CWifiMgr::getInstance().Forget(info.wszProfileName))
	{
		MessageBox(_T("忘记失败！"), _T("无线管理"));
	}
}


void CWifiMgrDlg::OnBnClickedButtonDisconnect()
{
	// TODO: 在此添加控件通知处理程序代码
	if (CWifiMgr::getInstance().m_bIsConnected)
	{
		if (CWifiMgr::getInstance().DisConnect(0))
		{
			MessageBox(_T("断开失败！"), _T("无线管理"));
		}
		else
		{
			MessageBoxTimeout(this->m_hWnd, _T("断开成功，请等待列表刷新..."), _T("请等待..."), MB_OK, 0, 1000);
		}
	}
	else
	{
		MessageBox(_T("当前未连接！"), _T("无线管理"));
	}
}


BOOL CWifiMgrDlg::DestroyWindow()
{
	// TODO: 在此添加专用代码和/或调用基类
	m_pDlgChannel->CloseWindow();
	m_pDlgChannel->DestroyWindow();
	delete m_pDlgChannel;
	m_pDlgChannel = NULL;

	InstanceOfNetworkMonitor().UnRegisteCallback();

	CWifiMgr::getInstance().RegisteCallback((WLAN_NOTIFICATION_CALLBACK)OnNotificationCallback, false, NULL);

	return CDialogEx::DestroyWindow();
}

void CWifiMgrDlg::WriteLog(SYSTEMTIME ct, DWORD NotificationSource, DWORD ncode, PVOID pData)
{
	int i = m_listLog.GetItemCount();

	CString strTime;
	CString strSource;
	CString strEvent;
	CString strSsid;
	CString strCode;
	CString strReason;

	strTime.Format(_T("%02d:%02d:%02d.%03d"), ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds);

	switch (NotificationSource)
	{
		case WLAN_NOTIFICATION_SOURCE_ACM:	
		{
			strSource = _T("WLAN_NOTIFICATION_SOURCE_ACM");
			if (ncode <= wlan_notification_acm_end)
			{
				strEvent.Format(_T("%hs"), notifyInfoACM[ncode]);
			}
			else
			{
				strEvent.Format(_T("%d"), ncode);
			}
		}
		break;
		case WLAN_NOTIFICATION_SOURCE_MSM:	
		{
			strSource = _T("WLAN_NOTIFICATION_SOURCE_MSM");
			if (ncode <= wlan_notification_msm_end)
			{
				strEvent.Format(_T("%hs"), notifyInfoMSM[ncode]);
			}
			else
			{
				strEvent.Format(_T("%d"), ncode);
			}
		}
		break;
		case WLAN_NOTIFICATION_SOURCE_ONEX:	
		{
			strSource = _T("WLAN_NOTIFICATION_SOURCE_ONEX");
			if ((ncode <= 3) && (ncode >= 1))
			{
				strEvent.Format(_T("%hs"), notifyInfoONEX[ncode]);
			}
			else
			{
				strEvent.Format(_T("%d"), ncode);
			}
		}
		break;
		default:
		{
			strSource.Format(_T("Unknown: %d"), NotificationSource);
		}
		break;
	}

	if (pData)
	{
		if (WLAN_NOTIFICATION_SOURCE_ACM == NotificationSource)
		{
			if (ncode == wlan_notification_acm_connection_start ||
				ncode == wlan_notification_acm_connection_complete ||
				ncode == wlan_notification_acm_connection_attempt_fail ||
				ncode == wlan_notification_acm_profile_change ||
				ncode == wlan_notification_acm_profile_name_change ||
				ncode == wlan_notification_acm_disconnecting ||
				ncode == wlan_notification_acm_disconnected)
			{
				PWLAN_CONNECTION_NOTIFICATION_DATA pConnData = (PWLAN_CONNECTION_NOTIFICATION_DATA)pData;

				if (pConnData->dot11Ssid.uSSIDLength > 0 && pConnData->dot11Ssid.uSSIDLength < DOT11_SSID_MAX_LENGTH)
				{
					//获取SSID
					char ucSSID[DOT11_SSID_MAX_LENGTH] = { 0 };
					strcpy_s(ucSSID, (char*)pConnData->dot11Ssid.ucSSID);

					strSsid.Format(_T("%ws"), util_string::utf8string2wstring(std::string(ucSSID)).c_str());
				}

				strCode.Format(_T("%d"), pConnData->wlanReasonCode);
				WCHAR bufReason[MAX_PATH] = { 0 };
				if (ERROR_SUCCESS == WlanReasonCodeToString(pConnData->wlanReasonCode, MAX_PATH, bufReason, NULL))
				{
					DBG_INFO("dwReasonCode: %ws", bufReason);
					strReason = CString(bufReason);
				}
			}
			else if (ncode == wlan_notification_acm_interface_arrival)
			{
				strReason = _T("网卡事件：启用或添加");
			}
			else if (ncode == wlan_notification_acm_interface_removal)
			{
				strReason = _T("网卡事件：禁用或删除");
			}
			else if (ncode == wlan_notification_acm_power_setting_change)
			{
				PWLAN_POWER_SETTING pPowerData = (PWLAN_POWER_SETTING)pData;
				switch (*pPowerData)
				{
				case wlan_power_setting_no_saving:
					strReason = _T("电源：wlan_power_setting_no_saving");
					break;
				case wlan_power_setting_low_saving:
					strReason = _T("电源：wlan_power_setting_low_saving");
					break;
				case wlan_power_setting_medium_saving:
					strReason = _T("电源：wlan_power_setting_medium_saving");
					break;
				case wlan_power_setting_maximum_saving:
					strReason = _T("电源：wlan_power_setting_maximum_saving");
					break;
				default:
					strReason = _T("电源：wlan_power_setting_invalid");
					break;
				}
			}
		}
		else if (WLAN_NOTIFICATION_SOURCE_MSM == NotificationSource)
		{
			if (ncode == wlan_notification_msm_signal_quality_change)
			{
				ULONG newQuality = *(ULONG*)(pData);
				strReason.Format(_T("new quality: %d"), newQuality);

				CWifiMgr::getInstance().UpdateCurrentWifiQuality(newQuality);

				if(m_bRefreshBySig)
					RefreshWifiList();
			}
			else if (ncode == wlan_notification_msm_radio_state_change)
			{
				PWLAN_PHY_RADIO_STATE pRadioState = (PWLAN_PHY_RADIO_STATE)pData;

				bool bHardwareRadioState = (pRadioState->dot11HardwareRadioState == dot11_radio_state_on);
				bool bSoftwareRadioState = (pRadioState->dot11SoftwareRadioState == dot11_radio_state_on);
				strReason.Format(_T("hardware: %hs, software: %hs"), 
					bHardwareRadioState ?"on":"off",
					bSoftwareRadioState ?"on":"off");
			}
		}

		free(pData);
		pData = NULL;
	}

	m_listLog.InsertItem(i, strTime);
	m_listLog.SetItemText(i, 1, strSource);
	m_listLog.SetItemText(i, 2, strEvent);
	m_listLog.SetItemText(i, 3, strSsid);
	m_listLog.SetItemText(i, 4, strCode);
	m_listLog.SetItemText(i, 5, strReason);

	if (m_bCheckAutoScroll)
	{
		m_listLog.EnsureVisible(i, FALSE);
	}
}

void CWifiMgrDlg::WriteLog2(SYSTEMTIME ct, GUID connectionId, DWORD newConnectivity)
{
	int i = m_listLog.GetItemCount();

	CString strTime;
	CString strSource;
	CString strEvent;
	CString strSsid;
	CString strCode;
	CString strReason;

	strTime.Format(_T("%02d:%02d:%02d.%03d"), ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds);

	strSource = _T("网络连接状态变化");
	strEvent.Format(_T("%hs"), util_string::guid_to_string(connectionId).c_str());
	strCode.Format(_T("0x%04X"), newConnectivity);

	//DISCONNECTED = 0,
	//IPV4_NOTRAFFIC = 0x1,
	//IPV6_NOTRAFFIC = 0x2,
	//IPV4_SUBNET = 0x10,
	//IPV4_LOCALNETWORK = 0x20,
	//IPV4_INTERNET = 0x40,
	//IPV6_SUBNET = 0x100,
	//IPV6_LOCALNETWORK = 0x200,
	//IPV6_INTERNET = 0x400
	if (newConnectivity == 0)
	{
		strReason += _T("DISCONNECTED");
	}
	else
	{								  
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV4_NOTRAFFIC)?_T("IPV4_NOTRAFFIC | "):_T("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV6_NOTRAFFIC)?_T("IPV6_NOTRAFFIC | "):_T("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV4_SUBNET)?_T("IPV4_SUBNET | "):_T("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV4_LOCALNETWORK)?_T("IPV4_LOCALNETWORK | "):_T("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV4_INTERNET)?_T("IPV4_INTERNET | "):_T("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV6_SUBNET)?_T("IPV6_SUBNET | "):_T("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV6_LOCALNETWORK)?_T("IPV6_LOCALNETWORK | "):_T("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV6_INTERNET)?_T("IPV6_INTERNET | "):_T("");

		strReason.Delete(strReason.GetLength() - 2, 2);
	}

	m_listLog.InsertItem(i, strTime);
	m_listLog.SetItemText(i, 1, strSource);
	m_listLog.SetItemText(i, 2, strEvent);
	m_listLog.SetItemText(i, 3, strSsid);
	m_listLog.SetItemText(i, 4, strCode);
	m_listLog.SetItemText(i, 5, strReason);

	if (m_bCheckAutoScroll)
	{
		m_listLog.EnsureVisible(i, FALSE);
	}
}

void CWifiMgrDlg::WriteLog3(SYSTEMTIME ct, BOOL bIsRecovery, int iStepOrReason)
{
	int i = m_listLog.GetItemCount();

	CString strTime;
	CString strSource;
	CString strEvent;
	CString strSsid;
	CString strCode;
	CString strReason;

	strTime.Format(_T("%02d:%02d:%02d.%03d"), ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds);

	strSource = _T("断网恢复");
	if (bIsRecovery)
	{
		strEvent = _T("执行恢复");

		//0		开始执行恢复   
		//1		已连接或正在连接，退出   
		//2		有自动连接WiFi，退出
		//3		重连上次连接WiFi成功
		//4		重连上次连接WiFi失败
		//5		重连评分最好WiFi成功
		//6		重连评分最好WiFi失败
		switch (iStepOrReason)
		{
		case 0:		strReason = _T("开始执行恢复");		break;
		case 1:		strReason = _T("已连接或正在连接，退出");		break;
		case 2:		strReason = _T("有自动连接WiFi，退出");		break;
		case 3:		strReason = _T("重连上次连接WiFi成功");		break;
		case 4:		strReason = _T("重连上次连接WiFi失败");		break;
		case 5:		strReason = _T("重连评分最好WiFi成功");		break;
		case 6:		strReason = _T("重连评分最好WiFi失败");		break;
		default:	strEvent = _T("未知操作");		break;
		}
	}
	else
	{
		strEvent = _T("断开原因");

		//0 用户手动断开或切换网络   1  WiFi自动断开   2 用户关闭了无线或打开飞行模式  3 用户禁用了网卡  4刚开机或刚初始化
		switch (iStepOrReason)
		{
		case 0:		strReason = _T("用户手动断开或切换网络");		break;
		case 1:		strReason = _T("WiFi自动断开");		break;
		case 2:		strReason = _T("无线关闭或飞行模式打开");		break;
		case 3:		strReason = _T("网卡禁用");		break;
		case 4:		strReason = _T("刚开机或刚初始化");		break;
		default:	strEvent = _T("未知操作");		break;
		}
	}

	m_listLog.InsertItem(i, strTime);
	m_listLog.SetItemText(i, 1, strSource);
	m_listLog.SetItemText(i, 2, strEvent);
	m_listLog.SetItemText(i, 3, strSsid);
	m_listLog.SetItemText(i, 4, strCode);
	m_listLog.SetItemText(i, 5, strReason);

	if (m_bCheckAutoScroll)
	{
		m_listLog.EnsureVisible(i, FALSE);
	}
}

void CWifiMgrDlg::RefreshWifiList()
{
	int i = 0;
	CString strIndex, strSsid, strSignal, strConnected, 
		strAutoConn, strHasProfile, strSecurity, strProtoCount, strProtos, 
		strChannels, strAuth, strCipher;

	CString strQuality, strRssi, strFreq, strScore;

	m_listWifi.DeleteAllItems();

	std::vector<WifiInfo> vecWifis = CWifiMgr::getInstance().GetAvailableWiFi();

	m_listWifi.SetRedraw(FALSE);  //解决界面刷新闪烁
	for (const WifiInfo& info : vecWifis)
	{
		CString strTxRate, strRxRate;

		strIndex.Format(_T("%d"), i + 1);
		if (strlen(info.szSSID) == 0)
		{
			strSsid = _T("隐藏的网络");
		}
		else
		{
			strSsid.Format(_T("%ws"), util_string::utf8string2wstring(std::string(info.szSSID)).c_str());
		}
		strSignal.Format(_T("%d"), info.ulSignalStrength);
		strConnected.Format(_T("%hs"), info.bIsConnected ? "True" : "False");
		strAutoConn.Format(_T("%hs"), info.bAutoConnect ? "True" : "False");
		strHasProfile.Format(_T("%hs"), info.bHasProfile ? "True" : "False");
		strSecurity.Format(_T("%hs"), info.bSecurityEnabled ? "True" : "False");
		strProtoCount.Format(_T("%d"), info.nProtos);
		strProtos.Format(_T("%hs"), info.szProtos);
		strChannels.Format(_T("%d"), info.nChannels);
		if (info.dot11DefaultAuthAlgorithm < ARRAYSIZE(notifyInfoAuth))
		{
			strAuth.Format(_T("%hs"), notifyInfoAuth[info.dot11DefaultAuthAlgorithm]);
		}
		else
		{
			strAuth.Format(_T("%d"), info.dot11DefaultAuthAlgorithm);
		}
		strCipher.Format(_T("%d"), info.dot11DefaultCipherAlgorithm);

		switch (info.ulFreqIndex)
		{
		case 2:	strFreq = _T("2.4G");	break;
		case 5:	strFreq = _T("5G");	break;
		case 6:	strFreq = _T("6G");	break;
		default:
			strFreq.Format(_T("%d"), info.ulFreqIndex);
			break;
		}

		strQuality.Format(_T("%d"), info.ulLinkQuality);
		strRssi.Format(_T("%d dBm"), info.lRssi);
		strScore.Format(_T("%d"), info.dwScore);

		if (info.bIsConnected)
		{
			strTxRate.Format(_T("%d M"), info.ulTxRateMbps);
			strRxRate.Format(_T("%d M"), info.ulRxRateMbps);
		}

		int j = 1;
		m_listWifi.InsertItem(i, strIndex);
		m_listWifi.SetItemText(i, j++, strSsid);
		m_listWifi.SetItemText(i, j++, strHasProfile);
		m_listWifi.SetItemText(i, j++, info.wszProfileName);
		m_listWifi.SetItemText(i, j++, strConnected);
		m_listWifi.SetItemText(i, j++, strTxRate);
		m_listWifi.SetItemText(i, j++, strRxRate);
		m_listWifi.SetItemText(i, j++, strAutoConn);
		m_listWifi.SetItemText(i, j++, strSecurity);
		m_listWifi.SetItemText(i, j++, strAuth);
		m_listWifi.SetItemText(i, j++, strCipher);
		m_listWifi.SetItemText(i, j++, strProtoCount);
		m_listWifi.SetItemText(i, j++, strProtos);
		m_listWifi.SetItemText(i, j++, strChannels);
		m_listWifi.SetItemText(i, j++, strSignal);
		m_listWifi.SetItemText(i, j++, strQuality);
		m_listWifi.SetItemText(i, j++, strRssi);
		m_listWifi.SetItemText(i, j++, strFreq);
		m_listWifi.SetItemText(i, j++, strScore);

		if (m_strSsidSelected == strSsid)
		{
			m_listWifi.SetSelectionMark(i);
		}

		i++;
	}
	m_listWifi.SetRedraw(TRUE);

	int index = m_listWifi.GetSelectionMark();
	if (index == -1)
	{
		index = 0;
	}
	m_pDlgChannel->SetChannelInfo(index);
}


void CWifiMgrDlg::OnBnClickedButtonChannel()
{
	// TODO: 在此添加控件通知处理程序代码
	if (m_pDlgChannel)
	{
		int index = m_listWifi.GetSelectionMark();
		if (index == -1)
		{
			index = 0;
		}
		m_pDlgChannel->SetChannelInfo(index);

		CRect rtDesk;
		CRect rtDlg;
		::GetWindowRect(::GetDesktopWindow(), &rtDesk);
		m_pDlgChannel->GetWindowRect(&rtDlg);
		int iXpos = rtDesk.Width() / 2 - rtDlg.Width() / 2;
		int iYpos = rtDesk.Height() / 2 - rtDlg.Height() / 2;

		m_pDlgChannel->SetWindowPos(NULL, iXpos, iYpos, 0, 0, SWP_NOOWNERZORDER | SWP_NOSIZE | SWP_NOZORDER);
		m_pDlgChannel->ShowWindow(SW_SHOW);
	}
}


void CWifiMgrDlg::OnNMCustomdrawList2(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMCUSTOMDRAW pNMCD = reinterpret_cast<LPNMCUSTOMDRAW>(pNMHDR);
	// TODO: 在此添加控件通知处理程序代码
	*pResult = 0;

	NMLVCUSTOMDRAW* pLVCD = reinterpret_cast<NMLVCUSTOMDRAW*>(pNMHDR);
	if (CDDS_PREPAINT == pLVCD->nmcd.dwDrawStage)
	{
		*pResult = CDRF_NOTIFYITEMDRAW;
	}
	else if (CDDS_ITEMPREPAINT == pLVCD->nmcd.dwDrawStage)
	{
		// This is the notification message for an item.  We'll request
		// notifications before each subitem's prepaint stage.
		*pResult = CDRF_NOTIFYSUBITEMDRAW;
	}
	else if ((CDDS_ITEMPREPAINT | CDDS_SUBITEM) == pLVCD->nmcd.dwDrawStage)
	{
		COLORREF clrNewTextColor, clrNewBkColor;
		int  nItem = static_cast<int>(pLVCD->nmcd.dwItemSpec);

		if (pLVCD->iSubItem == 8)
		{
			CString strTemp;
			strTemp = m_listWifi.GetItemText(nItem, 8);
			if (strTemp == _T("False"))
			{
				clrNewTextColor = RGB(0, 0, 0);		//Set the text 
				clrNewBkColor = RGB(255, 255, 0);
				pLVCD->clrText = clrNewTextColor;
				pLVCD->clrTextBk = clrNewBkColor;
			}
		}
		else
		{
			clrNewTextColor = RGB(0, 0, 0);		//Set the text 
			clrNewBkColor = RGB(255, 255, 255);
			pLVCD->clrText = clrNewTextColor;
			pLVCD->clrTextBk = clrNewBkColor;
		}

		std::vector<WifiInfo> vecWifis = CWifiMgr::getInstance().GetAvailableWiFi();

		if (nItem < vecWifis.size())
		{
			if (vecWifis[nItem].bIsConnected)
			{
				clrNewTextColor = RGB(0, 0, 0);		//Set the text 
				clrNewBkColor = RGB(0, 255, 0);
				pLVCD->clrText = clrNewTextColor;
				pLVCD->clrTextBk = clrNewBkColor;
			}
		}
		
		// Tell Windows to paint the control itself.
		*pResult = CDRF_DODEFAULT;
	}
}


void CWifiMgrDlg::OnLvnItemchangedList2(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMLISTVIEW pNMLV = reinterpret_cast<LPNMLISTVIEW>(pNMHDR);
	// TODO: 在此添加控件通知处理程序代码

	if (pNMLV->uChanged == LVIF_STATE)
	{
		if (pNMLV->uNewState & LVIS_SELECTED)
		{
			//处理内容
			int nItem = pNMLV->iItem;
			if (m_pDlgChannel)
				m_pDlgChannel->SetChannelInfo(nItem);

			m_strSsidSelected = m_listWifi.GetItemText(nItem, 1);
		}
	}

	*pResult = 0;
}


void CWifiMgrDlg::OnNMDblclkList2(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMITEMACTIVATE pNMItemActivate = reinterpret_cast<LPNMITEMACTIVATE>(pNMHDR);
	// TODO: 在此添加控件通知处理程序代码
	*pResult = 0;

	if (m_pDlgChannel)
	{
		m_pDlgChannel->SetChannelInfo(pNMItemActivate->iItem);

		CRect rtDesk;
		CRect rtDlg;
		::GetWindowRect(::GetDesktopWindow(), &rtDesk);
		m_pDlgChannel->GetWindowRect(&rtDlg);
		int iXpos = rtDesk.Width() / 2 - rtDlg.Width() / 2;
		int iYpos = rtDesk.Height() / 2 - rtDlg.Height() / 2;

		m_pDlgChannel->SetWindowPos(NULL, iXpos, iYpos, 0, 0, SWP_NOOWNERZORDER | SWP_NOSIZE | SWP_NOZORDER);
		m_pDlgChannel->ShowWindow(SW_SHOW);
	}
}


void CWifiMgrDlg::OnBnClickedCheckRecovery()
{
	// TODO: 在此添加控件通知处理程序代码
	UpdateData();
	g_bWiFiRecovery = (m_bRecovery) ? true : false;
}


void CWifiMgrDlg::OnNMRClickList1(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMITEMACTIVATE pNMItemActivate = reinterpret_cast<LPNMITEMACTIVATE>(pNMHDR);
	// TODO: 在此添加控件通知处理程序代码
	*pResult = 0;

	DWORD	dwPos = GetMessagePos();
	CPoint	point(LOWORD(dwPos), HIWORD(dwPos));

	m_popMenu->TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON, point.x, point.y, this);
}

void CWifiMgrDlg::OnLogAutoScroll()
{
	// TODO: 在此添加命令处理程序代码
	m_bCheckAutoScroll = !m_bCheckAutoScroll;
	
	if (m_bCheckAutoScroll)
	{
		m_popMenu->CheckMenuItem(ID_LOG_AUTOSCROLL, MF_BYCOMMAND | MF_CHECKED);
	}
	else
	{
		m_popMenu->CheckMenuItem(ID_LOG_AUTOSCROLL, MF_BYCOMMAND | MF_UNCHECKED);
	}
}

void CWifiMgrDlg::OnLogClear()
{
	// TODO: 在此添加命令处理程序代码
	m_listLog.DeleteAllItems();
}


void CWifiMgrDlg::OnLogSave()
{
	// TODO: 在此添加命令处理程序代码
	int nRows = m_listLog.GetItemCount();
	if (nRows == 0)
	{
		return;
	}

	TCHAR filePath[MAX_PATH] = { 0 };
	GetCurrentDirectory(MAX_PATH, filePath);

	CString  fileName;
	SYSTEMTIME ct;
	GetLocalTime(&ct);
	fileName.Format(_T("%04d-%02d-%02d %02d%02d%02d%03d.csv"), ct.wYear, ct.wMonth, ct.wDay, ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds);

	CString filePathName = CString(filePath) + _T("\\") + fileName;

	CFile file;
	if (!file.Open(filePathName, CFile::modeCreate | CFile::modeWrite))
	{
		return;
	}

	CString strColumnName;
	CHeaderCtrl* pHead = m_listLog.GetHeaderCtrl();

	int nCols = pHead->GetItemCount();
	for (int i = 0; i < nCols; i++)
	{
		HDITEM	hdi;
		TCHAR	lpBuffer[256] = { 0 };

		hdi.mask = HDI_TEXT;
		hdi.pszText = lpBuffer;
		hdi.cchTextMax = 256;

		pHead->GetItem(i, &hdi);
		strColumnName += lpBuffer;
		strColumnName += ",";
	}
	strColumnName += "\n";
	file.Write(strColumnName, strColumnName.GetLength() * sizeof(TCHAR));

	int i = 0;
	while (i < nRows)
	{
		CString strContent;
		int j = 0;
		while (j < nCols)
		{
			CString strCell = m_listLog.GetItemText(i, j++);
			strContent += strCell;
			strContent += ",";
		}
		strContent += "\n";
		file.Write(strContent, strContent.GetLength() * sizeof(TCHAR));
		i++;
	}
	file.Flush();
	file.Close();

	MessageBox(_T("保存成功！") + fileName);
}

void CWifiMgrDlg::OnLogRefreshBySig()
{
	// TODO: 在此添加命令处理程序代码
	m_bRefreshBySig = !m_bRefreshBySig;

	if (m_bRefreshBySig)
	{
		m_popMenu->CheckMenuItem(ID_LOG_BY_SIG, MF_BYCOMMAND | MF_CHECKED);
	}
	else
	{
		m_popMenu->CheckMenuItem(ID_LOG_BY_SIG, MF_BYCOMMAND | MF_UNCHECKED);
	}
}

void CWifiMgrDlg::OnAcceleratorCtrlX()
{
	// TODO: 在此添加命令处理程序代码
	m_listLog.DeleteAllItems();
}


BOOL CWifiMgrDlg::PreTranslateMessage(MSG* pMsg)
{
	// TODO: 在此添加专用代码和/或调用基类
	if (m_hAccel)
	{
		if (::TranslateAccelerator(m_hWnd, m_hAccel, pMsg))
		{
			return(TRUE);
		}
		else
		{
			/*if(pMsg->message == WM_KEYDOWN)
			{
				if(int(pMsg->wParam) == VK_F5 )
				{
					OnAcceleratorF5();
				}
				else if(GetAsyncKeyState(VK_CONTROL))
				{
					if( pMsg->wParam == 'O')
						OnAcceleratorCtrlO();
					else if( pMsg->wParam == 'F')
						OnAcceleratorCtrlF();
					else if( pMsg->wParam == 'T')
						OnAcceleratorCtrlT();
					else if( pMsg->wParam == 'J')
						OnAcceleratorCtrlJ();
					else if( pMsg->wParam == 'M')
						OnAcceleratorCtrlM();
					else if( pMsg->wParam == 'L')
						OnAcceleratorCtrlL();
				}
			}*/
		}
	}

	return CDialogEx::PreTranslateMessage(pMsg);
}

void CWifiMgrDlg::CheckWlanAPI()
{
	if (CWifiMgr::getInstance().CheckWlan())
	{
		CWifiMgr::getInstance().Reset();
		CWifiMgr::getInstance().RegisteCallback((WLAN_NOTIFICATION_CALLBACK)OnNotificationCallback, true, this);
	}
}

void CWifiMgrDlg::OnTimer(UINT_PTR nIDEvent)
{
	// TODO: 在此添加消息处理程序代码和/或调用默认值
	CheckWlanAPI();

	ConnInfo info = WR_GetConnInfo(CWifiMgr::getInstance().m_guidCurrentInf);
	CWifiMgr::getInstance().m_dwConnectivity = info.dwConnectivity;
	CWifiMgr::getInstance().m_guidCurrentConn = info.guidConn;

	GetDlgItem(IDC_STATIC_CONN_GUID)->
		SetWindowText(util_string::string2wstring(
			util_string::guid_to_string(CWifiMgr::getInstance().m_guidCurrentConn), std::locale("").name()).c_str());
	GetDlgItem(IDC_STATIC_ADAPTER_GUID)->
		SetWindowText(util_string::string2wstring(
			util_string::guid_to_string(CWifiMgr::getInstance().m_guidCurrentInf), std::locale("").name()).c_str());

	CString str;
	str.Format(_T("%d"), g_nRecoveryCount);
	GetDlgItem(IDC_STATIC_COUNT_R)->SetWindowText(str);

	DWORD newConnectivity = CWifiMgr::getInstance().m_dwConnectivity;
	if (newConnectivity == 0)
	{
		str += _T("DISCONNECTED");
	}
	else
	{
		str += (newConnectivity & NLM_CONNECTIVITY_IPV4_NOTRAFFIC) ? _T("IPV4_NOTRAFFIC | ") : _T("");
		str += (newConnectivity & NLM_CONNECTIVITY_IPV6_NOTRAFFIC) ? _T("IPV6_NOTRAFFIC | ") : _T("");
		str += (newConnectivity & NLM_CONNECTIVITY_IPV4_SUBNET) ? _T("IPV4_SUBNET | ") : _T("");
		str += (newConnectivity & NLM_CONNECTIVITY_IPV4_LOCALNETWORK) ? _T("IPV4_LOCALNETWORK | ") : _T("");
		str += (newConnectivity & NLM_CONNECTIVITY_IPV4_INTERNET) ? _T("IPV4_INTERNET | ") : _T("");
		str += (newConnectivity & NLM_CONNECTIVITY_IPV6_SUBNET) ? _T("IPV6_SUBNET | ") : _T("");
		str += (newConnectivity & NLM_CONNECTIVITY_IPV6_LOCALNETWORK) ? _T("IPV6_LOCALNETWORK | ") : _T("");
		str += (newConnectivity & NLM_CONNECTIVITY_IPV6_INTERNET) ? _T("IPV6_INTERNET | ") : _T("");

		str.Delete(str.GetLength() - 2, 2);
	}

	GetDlgItem(IDC_STATIC_CONNECTIVITY)->SetWindowText(str);

	CDialogEx::OnTimer(nIDEvent);
}
