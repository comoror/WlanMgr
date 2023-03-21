
// WifiMgrDlg.h: 头文件
//

#pragma once

#include "CChannelDlg.h"

// CWifiMgrDlg 对话框
class CWifiMgrDlg : public CDialogEx
{
// 构造
public:
	//static void OnNetConnChangeCallback(GUID connectionId, DWORD newConnectivity);
	//static void Dump(CWifiMgrDlg* pThis, SYSTEMTIME ct, DWORD NotificationSource, DWORD ncode, PVOID pData);
	//static void Dump2(CWifiMgrDlg* pThis, GUID connectionId, DWORD newConnectivity);
	//static void Dump3(BOOL bIsRecovery, SYSTEMTIME ct, int iStepOrReason);

	static CWifiMgrDlg* m_pThis;

	CWifiMgrDlg(CWnd* pParent = nullptr);	// 标准构造函数

	void WriteLog(SYSTEMTIME ct, DWORD NotificationSource, DWORD ncode, PVOID pData);
	void WriteLog2(SYSTEMTIME ct, GUID connectionId, DWORD newConnectivity);
	void WriteLog3(SYSTEMTIME ct, BOOL bIsRecovery, int iStepOrReason);
	void RefreshWifiList();

	void CheckWlanAPI();

	CString m_strSsidSelected;
	CString m_strProfileSelected;
	BOOL	m_bRefreshBySig;

// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_WIFIMGR_DIALOG };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);	// DDX/DDV 支持


// 实现
protected:
	HICON	m_hIcon;
	HACCEL	m_hAccel;
	CMenu	m_menuListLog;
	CMenu*	m_popMenu;

	BOOL	m_bCheckAutoScroll;
	HANDLE	m_hEventTrace;

	CChannelDlg* m_pDlgChannel;

	// 生成的消息映射函数
	virtual BOOL OnInitDialog();
	afx_msg void OnSysCommand(UINT nID, LPARAM lParam);
	afx_msg void OnPaint();
	afx_msg HCURSOR OnQueryDragIcon();
	DECLARE_MESSAGE_MAP()
public:
	afx_msg void OnBnClickedButtonRefresh();
	afx_msg void OnBnClickedButtonConnect();
	afx_msg void OnBnClickedButtonForget();
	afx_msg void OnBnClickedButtonDisconnect();
	CListCtrl m_listWifi;
	CListCtrl m_listLog;
	virtual BOOL DestroyWindow();
	afx_msg void OnNMCustomdrawList2(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnLvnItemchangedList2(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnBnClickedButtonChannel();
	afx_msg void OnNMDblclkList2(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnNMRClickList1(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnLogAutoScroll();
	afx_msg void OnLogClear();
	afx_msg void OnLogSave();
	afx_msg void OnAcceleratorCtrlX();
	virtual BOOL PreTranslateMessage(MSG* pMsg);
	afx_msg void OnTimer(UINT_PTR nIDEvent);
	afx_msg void OnLogRefreshBySig();
	afx_msg LRESULT OnWiFiListChange(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnLogListChange(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnLogListChange2(WPARAM wParam, LPARAM lParam);
};
