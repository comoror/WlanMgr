#pragma once
class CWmiHelper
{
public:
	CWmiHelper(CONST WCHAR* wszNameSpace);
	~CWmiHelper();

	DWORD GetSvcPid(CONST WCHAR* wszSvcName, BOOL bIsRunning);

private:
	HRESULT initCOM();

	bool	m_bIsInitOk;
	WCHAR	m_wszNameSpace[MAX_PATH];
};

