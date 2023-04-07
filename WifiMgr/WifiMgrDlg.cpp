
// WifiMgrDlg.cpp: 实现文件
//

#include "pch.h"
#include "framework.h"
#include "WifiMgr.h"
#include "WifiMgrDlg.h"
#include "afxdialogex.h"
#include "CWifiAuthDlg.h"

#include "CWifiMgr.h"
#include "CNetMon.h"
#include "Util_NetMgr.h"
#include "WlanManager.h"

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

//std::mutex g_mtxLog;
//std::mutex g_mtxList;

extern const char* notifyInfoACM[];
extern const char* notifyInfoMSM[];
extern const char* notifyInfoONEX[];
extern bool	g_bEnableUpdateConnectivity;

const char* notifyInfoAuth[] = {
	"INVALID",
	"OPEN", //"80211_OPEN", //1,
	"WEP",//"80211_SHARED_KEY", //2,
	"WPA-Enterprise",//"WPA", //3,
	"WPA-Personal",//"WPA_PSK", //4,
	"NONE",//"WPA_NONE", //5,               // used in NatSTA only
	"WPA2-Enterprise",//"RSNA", //6,
	"WPA2-Personal",//"RSNA_PSK", //7,
	"WPA3-Enterprise",//"WPA3", //8,               // means WPA3 Enterprise 192 bits
	"WPA3-Personal",//"WPA3_SAE", //9,
#if (NTDDI_VERSION >= NTDDI_WIN10_VB)
	"OWE", //10,
#endif
#if (NTDDI_VERSION >= NTDDI_WIN10_FE)
	"WPA3_ENT", //11,
#endif
};

typedef struct _LogConnData
{
	SYSTEMTIME ct;
	GUID connectionId;
	DWORD newConnectivity;

	_LogConnData()
	{
		GetLocalTime(&ct);
	}
}LogConnData;

static CNetMon& InstanceOfNetworkMonitor()
{
	static CNetMon instance;
	return instance;
}

void OnNetConnChangeCallback(GUID connectionId, DWORD newConnectivity)
{
	LogConnData* pConnData = new LogConnData;
	pConnData->connectionId = connectionId;
	pConnData->newConnectivity = newConnectivity;
	::PostMessage(CWifiMgrDlg::m_pThis->m_hWnd, WM_LOGLIST_CHANGE2, (WPARAM)pConnData, NULL);

	if (g_bEnableUpdateConnectivity)
	{
		CWifiMgr::getInstance().UpdateConnectivity();
	}
}

//void CWifiMgrDlg::Dump(CWifiMgrDlg* pThis, SYSTEMTIME ct, DWORD NotificationSource, DWORD NotificationCode, PVOID pData)
//{
//	g_mtxLog.lock();
//	m_pThis->WriteLog(ct, NotificationSource, NotificationCode, pData);
//	g_mtxLog.unlock();
//}

//void CWifiMgrDlg::Dump2(CWifiMgrDlg* pThis, GUID connectionId, DWORD newConnectivity)
//{
//	//std::thread([=] {
//	//	if (connectionId == CWifiMgr::getInstance().m_guidCurrentConn)
//	//	{
//	//		CWifiMgr::getInstance().m_dwConnectivity = newConnectivity;
//	//		CWifiMgr::getInstance().m_bIsConnected = (newConnectivity == 0) ? FALSE : TRUE;
//
//	//		CWifiMgr::getInstance().UpdateConnectivity();
//	//	}
//	//	}).detach();
//
//	SYSTEMTIME ct;
//	GetLocalTime(&ct);
//
//	g_mtxLog.lock();
//	m_pThis->WriteLog2(ct, connectionId, newConnectivity);
//	g_mtxLog.unlock();
//}

//void CWifiMgrDlg::Dump3(BOOL bIsRecovery, SYSTEMTIME ct, int iStepOrReason)
//{
//	g_mtxLog.lock();
//	m_pThis->WriteLog3(ct, bIsRecovery, iStepOrReason);
//	g_mtxLog.unlock();
//}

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
	m_bCheckAutoScroll(TRUE),
	m_bRefreshBySig(TRUE),
	m_hEventTrace(NULL)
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
	ON_NOTIFY(NM_RCLICK, IDC_LIST1, &CWifiMgrDlg::OnNMRClickList1)
	ON_COMMAND(ID_LOG_AUTOSCROLL, &CWifiMgrDlg::OnLogAutoScroll)
	ON_COMMAND(ID_LOG_CLEAR, &CWifiMgrDlg::OnLogClear)
	ON_COMMAND(ID_LOG_SAVE, &CWifiMgrDlg::OnLogSave)
	ON_COMMAND(ID_ACCELERATOR32778, &CWifiMgrDlg::OnAcceleratorCtrlX)
	ON_WM_TIMER()
	ON_COMMAND(ID_LOG_BY_SIG, &CWifiMgrDlg::OnLogRefreshBySig)
	ON_MESSAGE(WM_WIFILIST_CHANGE, &CWifiMgrDlg::OnWiFiListChange)
	ON_MESSAGE(WM_LOGLIST_CHANGE, &CWifiMgrDlg::OnLogListChange)
	ON_MESSAGE(WM_LOGLIST_CHANGE2, &CWifiMgrDlg::OnLogListChange2)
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
	m_listWifi.InsertColumn(i++, L"索引", LVCFMT_CENTER, 0);
	m_listWifi.InsertColumn(i++, L"SSID", LVCFMT_LEFT, 200);
	m_listWifi.InsertColumn(i++, L"HasProfile", LVCFMT_CENTER, 110);
	m_listWifi.InsertColumn(i++, L"配置文件", LVCFMT_LEFT, 200);
	m_listWifi.InsertColumn(i++, L"连接状态", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"发送速率", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"接收速率", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"自动连接", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"有密码", LVCFMT_CENTER, 100);
	m_listWifi.InsertColumn(i++, L"认证算法", LVCFMT_CENTER, 200);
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

	//WlanManager::StartWlanSvcDeamon();
	//WlanManager::LogStart();

	//start monitor Wifi status
	CWifiMgr::getInstance().RegisteCallback((WLAN_NOTIFICATION_CALLBACK)WlanManager::OnNotificationCallback, true, this);
	CWifiMgr::getInstance().Rescan();

	InstanceOfNetworkMonitor().RegisteCallback();

	m_pDlgChannel = new CChannelDlg();
	m_pDlgChannel->Create(IDD_DIALOG_CHANNEL, this);

#define SMART_WIRELESS_TRACE_EVENT		L"Global\\{CA9C6333-D6F3-4AAB-97BE-4D8660834334}"

	m_hEventTrace = CreateEvent(NULL, FALSE, TRUE, SMART_WIRELESS_TRACE_EVENT);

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

	if (info.bIsConnected)
	{
		MessageBox(_T("选中Wifi已连接"), _T("无线管理"));
		return;
	}

	if ((!info.bHasProfile))
	{
		if (info.wlanNetwork.bSecurityEnabled)
		{
			if (!(info.wlanNetwork.dot11DefaultAuthAlgorithm == DOT11_AUTH_ALGO_WPA_PSK ||  //WPA-Personal
				info.wlanNetwork.dot11DefaultAuthAlgorithm == DOT11_AUTH_ALGO_RSNA_PSK ||   //WPA2-Personal
				info.wlanNetwork.dot11DefaultAuthAlgorithm == DOT11_AUTH_ALGO_WPA3_SAE))    //WPA3-Personal
			{
				MessageBox(_T("选中Wifi认证方法不支持，请使用操作系统连接或联系IT管理员"), _T("无线管理"));
				return;
			}

			CWifiAuthDlg dlg;

			if (info.utf8ssid.length() > 0)
			{
				dlg.m_strSSID.Format(_T("%ws"), util_string::utf8string2wstring(std::string(info.utf8ssid)).c_str());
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

			if (CWifiMgr::getInstance().ConnectByPasscode(info, ssid, pin, dlg.m_bAutoConn))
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
			if (CWifiMgr::getInstance().ConnectOpenWifi(info))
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
		if (CWifiMgr::getInstance().ConnectByProfile(info, info.wlanNetwork.strProfileName))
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

	if (CWifiMgr::getInstance().Forget(info.wlanNetwork.strProfileName))
	{
		MessageBox(_T("忘记失败！"), _T("无线管理"));
	}
	else
	{
		MessageBoxTimeout(this->m_hWnd, _T("操作成功，请等待连接结果..."), _T("请等待..."), MB_OK, 0, 1000);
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
	InstanceOfNetworkMonitor().UnRegisteCallback();

	CWifiMgr::getInstance().RegisteCallback((WLAN_NOTIFICATION_CALLBACK)WlanManager::OnNotificationCallback, false, NULL);

	//WlanManager::LogStop();

	if (m_hEventTrace)
	{
		CloseHandle(m_hEventTrace);
	}

	//g_mtxLog.lock();
	//g_mtxLog.unlock();

	//g_mtxList.lock();
	//g_mtxList.unlock();

	m_pDlgChannel->CloseWindow();
	m_pDlgChannel->DestroyWindow();
	delete m_pDlgChannel;
	m_pDlgChannel = NULL;

	return CDialogEx::DestroyWindow();
}

ULONG getNewScore()
{
	std::vector<WifiInfo> vecWifis = CWifiMgr::getInstance().GetAvailableWiFi();

	for (const auto& info : vecWifis)
	{
		if (info.bIsConnected)
		{
			return info.dwScore;
		}
	}

	return 0;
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
					strReason = CString(bufReason);
				}
			}
			else if (ncode == wlan_notification_acm_scan_fail)
			{
				WLAN_REASON_CODE code = *(WLAN_REASON_CODE*)pData;

				strCode.Format(_T("%d"), code);
				WCHAR bufReason[MAX_PATH] = { 0 };
				if (ERROR_SUCCESS == WlanReasonCodeToString(code, MAX_PATH, bufReason, NULL))
				{
					strReason = CString(bufReason);
				}
				else
				{
					strReason.Format(_T("0x%08X"), code);
				}
			}
			else if (ncode == wlan_notification_acm_profile_name_change)
			{
				WCHAR* pName = (WCHAR*)pData;

				strReason = _T("old:");
				strReason += CString(pName);
				strReason = _T("and new:");
				pName += wcslen(pName) + 1;
				strReason += CString(pName);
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
			else if (ncode == wlan_notification_acm_screen_power_change)
			{
				BOOL bState = *(BOOL*)pData;

				strReason = _T("screen power: ");
				strReason += bState ? _T("on") : _T("off");
			}
		}
		else if (WLAN_NOTIFICATION_SOURCE_MSM == NotificationSource)
		{
			if (ncode == wlan_notification_msm_associating ||
				ncode == wlan_notification_msm_associated ||
				ncode == wlan_notification_msm_authenticating ||
				ncode == wlan_notification_msm_connected ||
				ncode == wlan_notification_msm_roaming_start ||
				ncode == wlan_notification_msm_roaming_end ||
				ncode == wlan_notification_msm_disassociating ||
				ncode == wlan_notification_msm_disconnected ||
				ncode == wlan_notification_msm_peer_join ||
				ncode == wlan_notification_msm_peer_leave ||
				ncode == wlan_notification_msm_adapter_removal)
			{
				PWLAN_MSM_NOTIFICATION_DATA pMsmData = (PWLAN_MSM_NOTIFICATION_DATA)pData;

				if (pMsmData->dot11Ssid.uSSIDLength > 0 && pMsmData->dot11Ssid.uSSIDLength < DOT11_SSID_MAX_LENGTH)
				{
					//获取SSID
					char ucSSID[DOT11_SSID_MAX_LENGTH] = { 0 };
					strcpy_s(ucSSID, (char*)pMsmData->dot11Ssid.ucSSID);

					strSsid.Format(_T("%ws"), util_string::utf8string2wstring(std::string(ucSSID)).c_str());
				}

				strCode.Format(_T("%d"), pMsmData->wlanReasonCode);
				WCHAR bufReason[MAX_PATH] = { 0 };
				if (ERROR_SUCCESS == WlanReasonCodeToString(pMsmData->wlanReasonCode, MAX_PATH, bufReason, NULL))
				{
					strReason = CString(bufReason);
				}
			}
			else if (ncode == wlan_notification_msm_signal_quality_change)
			{
				ULONG newQuality = *(ULONG*)(pData);
						
				CWifiMgr::getInstance().UpdateCurrentWifiQuality(newQuality);

				DBG_INFO("event: wlan_notification_msm_signal_quality_change, new quality: %d, new Score:%d",
					newQuality, CWifiMgr::getInstance().m_dwCurrentScore);

				if (m_bRefreshBySig)
				{
					::PostMessage(m_hWnd, WM_WIFILIST_CHANGE, 0, 0);
				}

				strReason.Format(_T("new quality: %d, new score: %d"), newQuality, CWifiMgr::getInstance().m_dwCurrentScore);
			}
			else if (ncode == wlan_notification_msm_radio_state_change)
			{
				PWLAN_PHY_RADIO_STATE pRadioState = (PWLAN_PHY_RADIO_STATE)pData;

				bool bHardwareRadioState = (pRadioState->dot11HardwareRadioState == dot11_radio_state_on);
				bool bSoftwareRadioState = (pRadioState->dot11SoftwareRadioState == dot11_radio_state_on);
				strReason.Format(_T("hardware: %hs software: %hs"), 
					bHardwareRadioState ?"on":"off",
					bSoftwareRadioState ?"on":"off");
			}
			else if (ncode == wlan_notification_msm_adapter_operation_mode_change)
			{
				ULONG opmode = *(ULONG*)(pData);
				switch (opmode)
				{
					case 0x00000000: strReason = _T("MODE_UNKNOWN			");
					case 0x00000001: strReason = _T("MODE_STATION			");
					case 0x00000002: strReason = _T("MODE_AP				");
					case 0x00000004: strReason = _T("MODE_EXTENSIBLE_STATION");
					case 0x00000008: strReason = _T("MODE_EXTENSIBLE_AP		");
					case 0x00000010: strReason = _T("MODE_WFD_DEVICE		");
					case 0x00000020: strReason = _T("MODE_WFD_GROUP_OWNER	");
					case 0x00000040: strReason = _T("MODE_WFD_CLIENT		");
					case 0x40000000: strReason = _T("MODE_MANUFACTURING		");
					case 0x80000000: strReason = _T("MODE_NETWORK_MONITOR	");
					default:
						strReason = _T("MODE_INVALID?");
				}
			}
		}

		//free(pData);
		//pData = NULL;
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

		//0	user disconnect or switch ap
		//1	auto disconnect
		//2	wifi off or flight mode on
		//3	netcard disabled
		//4	init state or session unlock
		//5 connect fail, try next
		switch ((CLOSE_REASON)iStepOrReason)
		{
		case CLOSE_REASON::initial:			strReason = _T("状态重置");		break;
		case CLOSE_REASON::user_close:		strReason = _T("用户手动断开或切换网络");		break;
		case CLOSE_REASON::auto_close:		strReason = _T("WiFi自动断开");		break;
		case CLOSE_REASON::radio_off:		strReason = _T("无线关闭或飞行模式打开");		break;
		case CLOSE_REASON::netcard_disable:	strReason = _T("网卡禁用");		break;
		case CLOSE_REASON::session_unlock:	strReason = _T("用户解锁登录");		break;
		case CLOSE_REASON::plugin_start:	strReason = _T("初始化");		break;
		case CLOSE_REASON::connect_fail:	strReason = _T("连接失败");		break;
		default:	strReason = _T("未知错误");					break;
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

VOID getWiFiProtosString(__in DWORD dwProtoFlags, __inout CHAR* szBuf, __in SIZE_T sizeBuf)
{
	DWORD n = 0;
	DWORD dwFlag = dwProtoFlags;
	CHAR szProtos[64] = { 0 };

	while (dwFlag)
	{
		if (dwFlag & 1)
		{
			if (n == 0)
			{
				strcat_s(szProtos, "?");
			}
			else
			{
				strcat_s(szProtos, strlen(szProtos) ? "/" : "");
#pragma warning(push)		
#pragma warning(disable:4996)
				CHAR buf[10] = { 0 };
				strcat_s(szProtos, _itoa(n, buf, 10));
#pragma warning(pop)
			}
		}

		dwFlag >>= 1;
		n++;
	}

	if (szBuf)
	{
		strcpy_s(szBuf, sizeBuf, szProtos);
	}
}

void CWifiMgrDlg::RefreshWifiList()
{
	std::vector<WifiInfo> vecWifis = CWifiMgr::getInstance().GetAvailableWiFi();

	int i = 0;
	int indexSelected = 0;

	CString strIndex, strKey, strSsid, strSignal, strConnected, 
		strAutoConn, strHasProfile, strSecurity, strProtoCount, strProtos, 
		strChannels, strAuth, strCipher;

	CString strQuality, strRssi, strFreq, strScore;

	m_listWifi.SetRedraw(FALSE);  //解决界面刷新闪烁
	int nTotalCount = m_listWifi.GetItemCount();

	for (const WifiInfo& info : vecWifis)
	{
		CString strTxRate, strRxRate;

		strIndex.Format(_T("%d"), i + 1);
		strKey.Format(_T("%d"), info.index);
		if (info.utf8ssid.length() == 0)
		{
			strSsid = _T("隐藏的网络");
		}
		else
		{
			strSsid.Format(_T("%ws"), util_string::utf8string2wstring(std::string(info.utf8ssid)).c_str());
		}
		strSignal.Format(_T("%d"), info.ulSignalQuality);
		strConnected.Format(_T("%hs"), info.bIsConnected ? "True" : "False");
		strHasProfile.Format(_T("%hs"), info.bHasProfile ? "True" : "False");
		strSecurity.Format(_T("%hs"), info.wlanNetwork.bSecurityEnabled ? "True" : "False");
		strChannels.Format(_T("%d"), info.nChannels);
		if (info.iAutoConnect == 2)
		{
			strAutoConn = _T("auto");
		}
		else if (info.iAutoConnect == 1)
		{
			strAutoConn = _T("manual");
		}
		else
		{
			strAutoConn = _T(" - ");
		}

		strProtoCount.Format(_T("%d"), info.nProtos);
		if (info.dwProtoFlags)
		{
			CHAR szProtos[64] = { 0 };
			getWiFiProtosString(info.dwProtoFlags, szProtos, 64);
			strProtos.Format(_T("WiFi %hs"), szProtos);
		}

		if (info.wlanNetwork.dot11DefaultAuthAlgorithm < ARRAYSIZE(notifyInfoAuth))
		{
			strAuth.Format(_T("%hs"), notifyInfoAuth[info.wlanNetwork.dot11DefaultAuthAlgorithm]);
		}
		else
		{
			strAuth.Format(_T("%d"), info.wlanNetwork.dot11DefaultAuthAlgorithm);
		}
		strCipher.Format(_T("%d"), info.wlanNetwork.dot11DefaultCipherAlgorithm);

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
		if (i < nTotalCount)
		{
			m_listWifi.SetItemText(i, 0, strIndex);
		}
		else
		{
			m_listWifi.InsertItem(i, strIndex);
		}
		m_listWifi.SetItemText(i, j++, strKey);
		m_listWifi.SetItemText(i, j++, strSsid);
		m_listWifi.SetItemText(i, j++, strHasProfile);
		m_listWifi.SetItemText(i, j++, info.wlanNetwork.strProfileName);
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

		if ((m_strSsidSelected == strSsid) && (m_strProfileSelected.Compare(info.wlanNetwork.strProfileName) == 0))
		{
			indexSelected = i;
		}

		i++;
	}
	if (i < nTotalCount)
	{
		int m = nTotalCount - 1;
		while (m > i)
		{
			m_listWifi.DeleteItem(m--);
		}
	}
	m_listWifi.SetRedraw(TRUE);

	m_listWifi.SetFocus();      // 获取焦点在列表上面
	// 设置第i行为选中的状态
	m_listWifi.SetItemState(indexSelected, LVNI_FOCUSED | LVIS_SELECTED, LVNI_FOCUSED | LVIS_SELECTED);

	m_pDlgChannel->SetChannelInfo(indexSelected);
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

		if (pLVCD->iSubItem == 9)
		{
			CString strTemp;
			strTemp = m_listWifi.GetItemText(nItem, 9);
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
			
			if (vecWifis[nItem].bIsCopy)
			{
				clrNewTextColor = RGB(220, 220, 220);		//Set the text 
				clrNewBkColor = RGB(255, 255, 255);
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

			m_strSsidSelected = m_listWifi.GetItemText(nItem, 2);
			m_strProfileSelected = m_listWifi.GetItemText(nItem, 4);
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


void CWifiMgrDlg::OnNMRClickList1(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMITEMACTIVATE pNMItemActivate = reinterpret_cast<LPNMITEMACTIVATE>(pNMHDR);
	// TODO: 在此添加控件通知处理程序代码
	*pResult = 0;

	CPoint	point;

	GetCursorPos(&point);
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

	CHAR filePath[MAX_PATH] = { 0 };
	CHAR fileName[MAX_PATH] = { 0 };
	CHAR filePathName[MAX_PATH] = { 0 };
	GetCurrentDirectoryA(MAX_PATH, filePath);

	SYSTEMTIME ct;
	GetLocalTime(&ct);
	sprintf_s(fileName, "%04d-%02d-%02d %02d%02d%02d%03d.csv", ct.wYear, ct.wMonth, ct.wDay, ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds);

	strcpy_s(filePathName, filePath);
	strcat_s(filePathName, "\\");
	strcat_s(filePathName, fileName);

	FILE* f = NULL;
	errno_t err = fopen_s(&f, filePathName, "a+");
	if (err != 0 || f == NULL)
	{
		return;
	}

	CHAR buf[1024] = { 0 };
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
	sprintf_s(buf, "%hs", util_string::wstring2utf8string(strColumnName.GetBuffer(0)).c_str());
	strColumnName.ReleaseBuffer();
	fwrite(buf, 1, strlen(buf), f);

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

		memset(buf, 0, sizeof(buf));
		sprintf_s(buf, "%hs", util_string::wstring2utf8string(strContent.GetBuffer(0)).c_str());
		strContent.ReleaseBuffer();
		fwrite(buf, 1, strlen(buf), f);
		i++;
	}
	fclose(f);
	f = NULL;

	CString strFileName;
	strFileName.Format(_T("%hs"), filePathName);
	MessageBox(_T("保存成功！") + strFileName);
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
	if (CWifiMgr::getInstance().CheckWlanSvc())
	{
		if (CWifiMgr::getInstance().OpenWlanHandle() == ERROR_SUCCESS)
		{
			CWifiMgr::getInstance().Reset();
			CWifiMgr::getInstance().RegisteCallback((WLAN_NOTIFICATION_CALLBACK)WlanManager::OnNotificationCallback, true, this);
			CWifiMgr::getInstance().Rescan();
		}
	}
}

void CWifiMgrDlg::OnTimer(UINT_PTR nIDEvent)
{
	// TODO: 在此添加消息处理程序代码和/或调用默认值
	//if (CWifiMgr::getInstance().m_bIsConnected)
	{
		CheckWlanAPI();
	}

	//CWifiMgr::getInstance().Rescan();

	//CWifiMgr::getInstance().UpdateConnectivity(TRUE);
	Util_NetMgr::GetConnInfo(CWifiMgr::getInstance().m_guidCurrentInf);

	GetDlgItem(IDC_STATIC_CONN_GUID)->
		SetWindowText(util_string::string2wstring(
			util_string::guid_to_string(CWifiMgr::getInstance().m_guidCurrentConn)).c_str());
	GetDlgItem(IDC_STATIC_ADAPTER_GUID)->
		SetWindowText(util_string::string2wstring(
			util_string::guid_to_string(CWifiMgr::getInstance().m_guidCurrentInf)).c_str());

	CString str;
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

LRESULT CWifiMgrDlg::OnWiFiListChange(WPARAM wParam, LPARAM lParam)
{
	RefreshWifiList();

	return 0;
}

LRESULT CWifiMgrDlg::OnLogListChange(WPARAM wParam, LPARAM lParam)
{
	LogWlanEventData* pEventData = (LogWlanEventData*)wParam;
	LogReasonData* pReasonData = (LogReasonData*)lParam;

	if (pEventData)
	{
		WriteLog(pEventData->ct, pEventData->NotificationSource, pEventData->NotificationCode, pEventData->pData);
		delete pEventData;
		pEventData = NULL;
	}
	if (pReasonData)
	{
		WriteLog3(pReasonData->ct, FALSE, (int)pReasonData->iReason);
		delete pReasonData;
		pReasonData = NULL;
	}

	return 0;
}

LRESULT CWifiMgrDlg::OnLogListChange2(WPARAM wParam, LPARAM lParam)
{
	LogConnData* pConnData = (LogConnData*)wParam;

	if (pConnData)
	{
		WriteLog2(pConnData->ct, pConnData->connectionId, pConnData->newConnectivity);
		delete pConnData;
		pConnData = NULL;
	}

	return 0;
}