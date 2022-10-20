#pragma once

class CWlanMgr
{
public:
	static CWlanMgr& getInstance()
	{
		static CWlanMgr _singleInstance;
		return _singleInstance;
	}

private:
	CWlanMgr();
	~CWlanMgr() {}

public:
	DWORD RegisteCallback(WLAN_NOTIFICATION_CALLBACK callbackfunc, bool bRegister);

private:
	HANDLE m_wlanHandle;
};

