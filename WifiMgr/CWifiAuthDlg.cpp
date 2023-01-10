// CWifiAuthDlg.cpp: 实现文件
//

#include "pch.h"
#include "WifiMgr.h"
#include "CWifiAuthDlg.h"
#include "afxdialogex.h"


// CWifiAuthDlg 对话框

IMPLEMENT_DYNAMIC(CWifiAuthDlg, CDialogEx)

CWifiAuthDlg::CWifiAuthDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_DIALOG_AUTH, pParent)
	, m_strSSID(_T(""))
	, m_strPin(_T(""))
	, m_bAutoConn(FALSE)
{

}

CWifiAuthDlg::~CWifiAuthDlg()
{
}

void CWifiAuthDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_EDIT_SSID, m_strSSID);
	DDX_Text(pDX, IDC_EDIT_PIN, m_strPin);
	DDX_Check(pDX, IDC_CHECK_AUTO, m_bAutoConn);
}


BEGIN_MESSAGE_MAP(CWifiAuthDlg, CDialogEx)
	ON_BN_CLICKED(IDOK, &CWifiAuthDlg::OnBnClickedOk)
END_MESSAGE_MAP()

BOOL CWifiAuthDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	// TODO:  在此添加额外的初始化
	if (m_strSSID.GetLength() == 0)
	{
		GetDlgItem(IDC_EDIT_SSID)->EnableWindow();
	}

	return TRUE;  // return TRUE unless you set the focus to a control
				  // 异常: OCX 属性页应返回 FALSE
}

// CWifiAuthDlg 消息处理程序


void CWifiAuthDlg::OnBnClickedOk()
{
	UpdateData();

	// TODO: 在此添加控件通知处理程序代码
	CDialogEx::OnOK();
}


