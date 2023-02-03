
// WifiMgrDlg.h: 头文件
//

#pragma once

#include "CChannelDlg.h"

// CWifiMgrDlg 对话框
class CWifiMgrDlg : public CDialogEx
{
// 构造
public:
	static void OnNotificationCallback(PVOID pNotifyData, PVOID pContext);
	static void OnNetConnChangeCallback(GUID connectionId, DWORD newConnectivity);
	static void Dump(CWifiMgrDlg* pThis, DWORD NotificationSource, DWORD ncode, PVOID pData);
	static void Dump2(CWifiMgrDlg* pThis, GUID connectionId, DWORD newConnectivity);
	static void RefreshUI(CWifiMgrDlg* pThis);

	static CWifiMgrDlg* m_pThis;

	CWifiMgrDlg(CWnd* pParent = nullptr);	// 标准构造函数

	void WriteLog(DWORD NotificationSource, DWORD ncode, PVOID pData);
	void WriteLog2(GUID connectionId, DWORD newConnectivity);
	void RefreshWifiList();

	CString m_strSsidSelected;

// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_WIFIMGR_DIALOG };
#endif

	protected:
	virtual void DoDataExchange(CDataExchange* pDX);	// DDX/DDV 支持


// 实现
protected:
	HICON m_hIcon;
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
};
