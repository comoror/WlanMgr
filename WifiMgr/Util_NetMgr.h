#pragma once

typedef struct _ConnInfo
{
	GUID	guidInf;
	GUID	guidConn;
	DWORD	dwConnectivity;
}ConnInfo, * PConnInfo;

namespace Util_NetMgr
{
	ConnInfo GetConnInfo(GUID guidIf);

	DWORD GetConnectivity(GUID guidIf);

	GUID GetConnectionGUID(GUID guidIf);
};

