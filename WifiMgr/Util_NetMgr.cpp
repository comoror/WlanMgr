#include "pch.h"
#include <netlistmgr.h>

#include "Util_Dbg.h"
#include "Util_String.h"

#include "Util_NetMgr.h"

ConnInfo Util_NetMgr::GetConnInfo(GUID guidIf)
{
	ConnInfo info = { 0 };
	info.guidInf = guidIf;

	HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED | COINIT_DISABLE_OLE1DDE);
	if (FAILED(hr))
	{
		DBG_ERROR("CoInitializeEx fail: 0x%08x", hr);
		return info;
	}
	CComPtr<INetworkListManager> _pNLM = NULL;
	CComPtr<IEnumNetworkConnections> _pNetworkConns = NULL;
	NLM_CONNECTIVITY connectivity = NLM_CONNECTIVITY::NLM_CONNECTIVITY_DISCONNECTED;
	GUID	guidConn = GUID_NULL;
	do
	{
		hr = CoCreateInstance(CLSID_NetworkListManager, NULL, CLSCTX_ALL, IID_INetworkListManager, (LPVOID*)&_pNLM);
		if (FAILED(hr))
		{
			DBG_ERROR("CoCreateInstance fail: 0x%08x", hr);
			break;
		}

		hr = _pNLM->GetNetworkConnections(&_pNetworkConns);
		if (FAILED(hr))
		{
			break;
		}

		ULONG count = 0;
		while (1)
		{
			CComPtr<INetworkConnection> _pNetworkConn = NULL;
			hr = _pNetworkConns->Next(1, &_pNetworkConn, &count);
			if (hr != S_OK)
			{
				break;
			}

			GUID infGUID;
			hr = _pNetworkConn->GetAdapterId(&infGUID);
			if (hr == S_OK && infGUID == guidIf)
			{
				hr = _pNetworkConn->GetConnectivity(&connectivity);
				if (hr != S_OK)
				{
					DBG_ERROR("GetConnectivity fail:0x%08X", hr);
					continue;
				}

				hr = _pNetworkConn->GetConnectionId(&guidConn);
				if (hr != S_OK)
				{
					DBG_ERROR("GetConnectionId fail:0x%08X", hr);
					continue;
				}

				DBG_INFO("ConnectionId: %hs, Connectivity: 0x%X", util_string::guid_to_string(guidConn).c_str(), connectivity);
			}
		}

	} while (FALSE);

	if (_pNetworkConns)
	{
		_pNetworkConns.Release();
		_pNetworkConns = NULL;
	}

	if (_pNLM)
	{
		_pNLM.Release();
		_pNLM = NULL;
	}

	CoUninitialize();		//COM清理，必须

	info.dwConnectivity = connectivity;
	info.guidConn = guidConn;

	return info;
}

DWORD Util_NetMgr::GetConnectivity(GUID guidIf)
{
	HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED | COINIT_DISABLE_OLE1DDE);
	if (FAILED(hr))
	{
		DBG_ERROR("CoInitializeEx fail: 0x%08x", hr);
		return 0;
	}
	CComPtr<INetworkListManager> _pNLM = NULL;
	CComPtr<IEnumNetworkConnections> _pNetworkConns = NULL;
	NLM_CONNECTIVITY connectivity = NLM_CONNECTIVITY::NLM_CONNECTIVITY_DISCONNECTED;

	do
	{
		hr = CoCreateInstance(CLSID_NetworkListManager, NULL, CLSCTX_ALL, IID_INetworkListManager, (LPVOID*)&_pNLM);
		if (FAILED(hr))
		{
			DBG_ERROR("CoCreateInstance fail: 0x%08x", hr);
			break;
		}

		hr = _pNLM->GetNetworkConnections(&_pNetworkConns);
		if (FAILED(hr))
		{
			break;
		}

		ULONG count = 0;
		while (1)
		{
			CComPtr<INetworkConnection> _pNetworkConn = NULL;
			hr = _pNetworkConns->Next(1, &_pNetworkConn, &count);
			if (hr != S_OK)
			{
				break;
			}

			GUID infGUID;
			hr = _pNetworkConn->GetAdapterId(&infGUID);
			if (hr == S_OK && infGUID == guidIf)
			{
				hr = _pNetworkConn->GetConnectivity(&connectivity);
				if (hr == S_OK)
				{
					DBG_TRACE("Connectivity: %d", connectivity);
				}
			}
		}

	} while (FALSE);

	if (_pNetworkConns)
	{
		_pNetworkConns.Release();
		_pNetworkConns = NULL;
	}

	if (_pNLM)
	{
		_pNLM.Release();
		_pNLM = NULL;
	}

	CoUninitialize();		//COM清理，必须

	return connectivity;
}

GUID Util_NetMgr::GetConnectionGUID(GUID guidIf)
{
	HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED | COINIT_DISABLE_OLE1DDE);
	if (FAILED(hr))
	{
		DBG_ERROR("CoInitializeEx fail: 0x%08x", hr);
		return GUID_NULL;
	}
	CComPtr<INetworkListManager> _pNLM = NULL;
	CComPtr<IEnumNetworkConnections> _pNetworkConns = NULL;
	GUID guidConn = GUID_NULL;

	do
	{
		hr = CoCreateInstance(CLSID_NetworkListManager, NULL, CLSCTX_ALL, IID_INetworkListManager, (LPVOID*)&_pNLM);
		if (FAILED(hr))
		{
			DBG_ERROR("CoCreateInstance fail: 0x%08x", hr);
			break;
		}

		hr = _pNLM->GetNetworkConnections(&_pNetworkConns);
		if (FAILED(hr))
		{
			break;
		}

		ULONG count = 0;
		while (1)
		{
			CComPtr<INetworkConnection> _pNetworkConn = NULL;
			hr = _pNetworkConns->Next(1, &_pNetworkConn, &count);
			if (hr != S_OK)
			{
				break;
			}

			GUID infGUID;
			hr = _pNetworkConn->GetAdapterId(&infGUID);
			if (hr == S_OK && infGUID == guidIf)
			{
				hr = _pNetworkConn->GetConnectionId(&guidConn);
				if (hr == S_OK)
				{
					DBG_TRACE("ConnectionId: %hs\n", util_string::guid_to_string(guidConn).c_str());
				}
			}
		}

	} while (FALSE);

	if (_pNetworkConns)
	{
		_pNetworkConns.Release();
		_pNetworkConns = NULL;
	}

	if (_pNLM)
	{
		_pNLM.Release();
		_pNLM = NULL;
	}

	CoUninitialize();		//COM清理，必须

	return guidConn;
}
