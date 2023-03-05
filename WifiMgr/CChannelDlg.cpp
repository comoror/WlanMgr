// CChannelDlg.cpp: 实现文件
//

#include "pch.h"
#include "WifiMgr.h"
#include "CChannelDlg.h"
#include "afxdialogex.h"
#include "CWifiMgr.h"

extern VOID getWiFiProtosString(__in DWORD dwProtoFlags, __inout CHAR* szProtos, __in SIZE_T sizeBuf);

// CChannelDlg 对话框

IMPLEMENT_DYNAMIC(CChannelDlg, CDialogEx)

CChannelDlg::CChannelDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_DIALOG_CHANNEL, pParent)
{

}

CChannelDlg::~CChannelDlg()
{
}

void CChannelDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_LIST1, m_listChannel);
}


BEGIN_MESSAGE_MAP(CChannelDlg, CDialogEx)
	ON_NOTIFY(NM_CUSTOMDRAW, IDC_LIST1, &CChannelDlg::OnNMCustomdrawList1)
END_MESSAGE_MAP()


// CChannelDlg 消息处理程序


BOOL CChannelDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	// TODO:  在此添加额外的初始化
	m_listChannel.SetExtendedStyle(m_listChannel.GetExtendedStyle() | LVS_EX_GRIDLINES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
	int i = 0;
	m_listChannel.InsertColumn(i++, L"序号", LVCFMT_CENTER, 80);
	m_listChannel.InsertColumn(i++, L"连接状态", LVCFMT_CENTER, 100);
	m_listChannel.InsertColumn(i++, L"连接质量", LVCFMT_CENTER, 100);
	m_listChannel.InsertColumn(i++, L"强度", LVCFMT_CENTER, 100);
	m_listChannel.InsertColumn(i++, L"协议", LVCFMT_CENTER, 100);
	m_listChannel.InsertColumn(i++, L"频段", LVCFMT_CENTER, 100);
	m_listChannel.InsertColumn(i++, L"MAC", LVCFMT_CENTER, 200);

	return TRUE;  // return TRUE unless you set the focus to a control
				  // 异常: OCX 属性页应返回 FALSE
}

VOID CChannelDlg::SetChannelInfo(DWORD row)
{
	std::vector<WifiInfo> vecWifis = CWifiMgr::getInstance().GetAvailableWiFi();
	if (row >= vecWifis.size())
	{
		m_listChannel.DeleteAllItems();

		return;
	}

	WifiInfo wifi = vecWifis[row];
	DWORD index = wifi.index;

	std::map<DWORD, std::vector<WifiChannel>> mapChannels = CWifiMgr::getInstance().GetWiFiChannels();
	if (mapChannels.find(index) == mapChannels.end())
	{
		m_listChannel.DeleteAllItems();
		return;
	}
	CString strCol, strSsid;

	strCol.Format(_T("%d"), row + 1);
	if (wifi.utf8ssid.length() == 0)
	{
		strSsid = _T("隐藏的网络");
	}
	else
	{
		strSsid.Format(_T("%ws"), util_string::utf8string2wstring(std::string(wifi.utf8ssid)).c_str());
	}
	GetDlgItem(IDC_STATIC_INDEX)->SetWindowText(strCol);
	GetDlgItem(IDC_STATIC_SSID)->SetWindowText(strSsid);

	std::vector<WifiChannel>& vecChannel = mapChannels[index];
	int nTotalCount = m_listChannel.GetItemCount();

	CString strIndex, strConnected, strFreq, strQuality, strRssi, strProtos;
	int i = 0;
	for (const auto& channel : vecChannel)
	{
		strIndex.Format(_T("%d"), i + 1);

		strConnected.Format(_T("%hs"), channel.bIsConnected ? "True" : "");
		strQuality.Format(_T("%d"), channel.wlanBssEntry.uLinkQuality);
		strRssi.Format(_T("%d dBm"), channel.wlanBssEntry.lRssi);

		if (channel.dwProtoFlags)
		{
			CHAR szProtos[64] = { 0 };
			getWiFiProtosString(channel.dwProtoFlags, szProtos, 64);
			strProtos.Format(_T("WiFi %hs"), szProtos);
		}

		switch (channel.ulFreqIndex)
		{
		case 2:	strFreq = _T("2.4G");	break;
		case 5:	strFreq = _T("5G");	break;
		case 6:	strFreq = _T("6G");	break;
		default:
			strFreq.Format(_T("%d"), channel.ulFreqIndex);
			break;
		}

		CString strMAC;
		CString strTemp;

		for (int m = 0; m < 6; m++)
		{
			strTemp.Format(_T("%02X"), channel.wlanBssEntry.dot11Bssid[m]);
			strMAC += strTemp;
			if (m < 5)
			{
				strMAC += _T(":");
			}
		}

		int j = 1;
		if (i < nTotalCount)
		{
			m_listChannel.SetItemText(i, 0, strIndex);
		}
		else
		{
			m_listChannel.InsertItem(i, strIndex);
		}

		m_listChannel.SetItemText(i, j++, strConnected);
		m_listChannel.SetItemText(i, j++, strQuality);
		m_listChannel.SetItemText(i, j++, strRssi);
		m_listChannel.SetItemText(i, j++, strProtos);
		m_listChannel.SetItemText(i, j++, strFreq);
		m_listChannel.SetItemText(i, j++, strMAC);
		i++;
	}
	if (i < nTotalCount)
	{
		int m = nTotalCount - 1;
		while (m > i)
		{
			m_listChannel.DeleteItem(m--);
		}
	}
}


void CChannelDlg::OnNMCustomdrawList1(NMHDR* pNMHDR, LRESULT* pResult)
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

		CString strTemp;
		strTemp = m_listChannel.GetItemText(nItem, 1);
		if (strTemp == _T("True"))
		{
			clrNewTextColor = RGB(0, 0, 0);		//Set the text 
			clrNewBkColor = RGB(0, 255, 0);
			pLVCD->clrText = clrNewTextColor;
			pLVCD->clrTextBk = clrNewBkColor;
		}

		// Tell Windows to paint the control itself.
		*pResult = CDRF_DODEFAULT;
	}
}
