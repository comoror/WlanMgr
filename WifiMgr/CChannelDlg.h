#pragma once


// CChannelDlg 对话框

class CChannelDlg : public CDialogEx
{
	DECLARE_DYNAMIC(CChannelDlg)

public:
	CChannelDlg(CWnd* pParent = nullptr);   // 标准构造函数
	virtual ~CChannelDlg();

	VOID SetChannelInfo(DWORD row);

// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_DIALOG_CHANNEL };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持

	DECLARE_MESSAGE_MAP()
public:
	CListCtrl m_listChannel;
	virtual BOOL OnInitDialog();
	afx_msg void OnNMCustomdrawList1(NMHDR* pNMHDR, LRESULT* pResult);
};
