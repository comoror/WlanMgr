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
	DDX_Text(pDX, IDC_EDIT_PIN, m_strPin);
	DDX_Check(pDX, IDC_CHECK_AUTO, m_bAutoConn);
}


BEGIN_MESSAGE_MAP(CWifiAuthDlg, CDialogEx)
	ON_BN_CLICKED(IDOK, &CWifiAuthDlg::OnBnClickedOk)
END_MESSAGE_MAP()


// CWifiAuthDlg 消息处理程序


void CWifiAuthDlg::OnBnClickedOk()
{
	UpdateData();

	// TODO: 在此添加控件通知处理程序代码
	CDialogEx::OnOK();
}
