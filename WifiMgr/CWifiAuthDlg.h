#pragma once


// CWifiAuthDlg 对话框

class CWifiAuthDlg : public CDialogEx
{
	DECLARE_DYNAMIC(CWifiAuthDlg)

public:
	CWifiAuthDlg(CWnd* pParent = nullptr);   // 标准构造函数
	virtual ~CWifiAuthDlg();

// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_DIALOG_AUTH };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持

	DECLARE_MESSAGE_MAP()
public:
	CString m_strSSID;
	CString m_strPin;
	BOOL m_bAutoConn;
	afx_msg void OnBnClickedOk();
	virtual BOOL OnInitDialog();
};
