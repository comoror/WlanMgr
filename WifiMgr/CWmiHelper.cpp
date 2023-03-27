#include "pch.h"
#include "CWmiHelper.h"
#include <comdef.h>
#include <atlbase.h>
#include <Wbemidl.h>

#pragma comment(lib, "wbemuuid.lib")

#ifdef DEBUG
#define LOG printf
#else
#define LOG
#endif

#define    BREAK_ON_FAIL(hRes)     if (FAILED(hRes))  \
{  \
    LOG("line %d fail: %x\n", __LINE__, hRes);  \
    break;  \
}

#define    EXIT_ON_FAIL(hRes)     if (FAILED(hRes))  \
{  \
    LOG("line %d fail: %x\n", __LINE__, hRes);  \
    return hRes;  \
}

CWmiHelper::CWmiHelper(CONST WCHAR* wszNameSpace)
{
	if (S_OK == initCOM())
	{
		m_bIsInitOk = true;
		wcscpy_s(m_wszNameSpace, wszNameSpace);
	}
	else
	{
		m_bIsInitOk = false;
	}
}

CWmiHelper::~CWmiHelper()
{
	if (m_bIsInitOk)
	{
		CoUninitialize();
	}
}


HRESULT CWmiHelper::initCOM()
{
    HRESULT hRes = S_OK;

    // Initialize COM
    hRes = CoInitializeEx(0, COINIT_MULTITHREADED);
    EXIT_ON_FAIL(hRes);

    // Set general COM security levels --------------------------
    hRes = CoInitializeSecurity(
        NULL,
        -1,                          // COM negotiates service
        NULL,                        // Authentication services
        NULL,                        // Reserved
        RPC_C_AUTHN_LEVEL_DEFAULT,   // Default authentication 
        RPC_C_IMP_LEVEL_IMPERSONATE, // Default Impersonation
        NULL,                        // Authentication info
        EOAC_NONE,                   // Additional capabilities 
        NULL                         // Reserved
    );
    EXIT_ON_FAIL(hRes);

    return hRes;
}

DWORD CWmiHelper::GetSvcPid(CONST WCHAR* wszSvcName, BOOL bIsRunning)
{
	if (m_bIsInitOk == false)
	{
		LOG("COM init fail, return\n");
		return 0;
	}
	DWORD dwPid = 0;

	HRESULT hRes = S_OK;
	CComPtr<IWbemLocator> pLoc;
	CComPtr<IWbemServices> pSvc;
	CComPtr<IEnumWbemClassObject> pEnumerator;
	CComPtr<IWbemClassObject> pclsObj;
	ULONG uReturn = 0;

	do
	{
		// Obtain the initial locator to WMI -------------------------
		hRes = pLoc.CoCreateInstance(CLSID_WbemLocator);
		//hRes = CoCreateInstance(
		//    CLSID_WbemLocator,
		//    0,
		//    CLSCTX_INPROC_SERVER,
		//    IID_IWbemLocator, (LPVOID*)&pLoc);
		BREAK_ON_FAIL(hRes);

		// Connect to WMI through the IWbemLocator::ConnectServer method

		// Connect to the namespace
		// and obtain pointer pSvc to make IWbemServices calls.
		hRes = pLoc->ConnectServer(
			_bstr_t(m_wszNameSpace),
			NULL,
			NULL,
			0,
			NULL,
			0,
			0,
			&pSvc
		);
		BREAK_ON_FAIL(hRes);

		// Set security levels for the proxy ------------------------

		hRes = CoSetProxyBlanket(
			pSvc,                      // Indicates the proxy to set
			RPC_C_AUTHN_WINNT,           // RPC_C_AUTHN_xxx 
			RPC_C_AUTHZ_NONE,            // RPC_C_AUTHZ_xxx 
			NULL,                        // Server principal name 
			RPC_C_AUTHN_LEVEL_CALL,      // RPC_C_AUTHN_LEVEL_xxx 
			RPC_C_IMP_LEVEL_IMPERSONATE, // RPC_C_IMP_LEVEL_xxx
			NULL,                        // client identity
			EOAC_NONE                    // proxy capabilities 
		);
		BREAK_ON_FAIL(hRes);

		WCHAR wszQueryStr[MAX_PATH] = { 0 };
		wcscpy_s(wszQueryStr, L"SELECT * FROM Win32_Service Where Name = \"");
		wcscat_s(wszQueryStr, wszSvcName);
		wcscat_s(wszQueryStr, L"\"");
		if (bIsRunning)
		{
			wcscat_s(wszQueryStr, L" And State=\"Running\"");
		}

		hRes = pSvc->ExecQuery(
			_bstr_t(L"WQL"),
			_bstr_t(wszQueryStr),
			WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
			NULL,
			&pEnumerator);
		BREAK_ON_FAIL(hRes);

		hRes = pEnumerator->Next(WBEM_INFINITE, 1,
			&pclsObj, &uReturn);
		BREAK_ON_FAIL(hRes);

		if (0 == uReturn)
		{
			hRes = E_FAIL;
			break;
		}

		VARIANT vtProp1;
		VARIANT vtProp2;
		VariantInit(&vtProp1);
		VariantInit(&vtProp2);

		// Get the value of the Name property
		hRes = pclsObj->Get(L"ProcessId", 0, &vtProp1, 0, 0);
		if (hRes == S_OK)
		{
			LOG("ProcessId : %d\n", vtProp2.ulVal);  //UInt32
			dwPid = vtProp1.ulVal;
		}
		else
		{
			LOG("get ProcessId fail : 0x%08X\n", hRes);
		}
		// Get the value of the Name property
		hRes = pclsObj->Get(L"State", 0, &vtProp2, 0, 0);
		if (hRes == S_OK)
		{
			LOG("State : %ws\n", vtProp2.bstrVal);  //String
		}
		else
		{
			LOG("get State fail : 0x%08X\n", hRes);
		}
		VariantClear(&vtProp1);
		VariantClear(&vtProp2);

	} while (FALSE);

	return dwPid;
}
