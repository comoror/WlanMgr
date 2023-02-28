#include <Windows.h>
#include "CNetMon.h"
#include "Log.h"
#include "NetConnNotify.h"

std::string guid_to_string(GUID guid)
{
	std::string result;
	char buff[40] = { 0 }; // Maximum hyphenated GUID length with braces is 38 + null terminator
	sprintf_s(buff, sizeof(buff),
		"{%08lX-%04hX-%04hX-%02hhX%02hhX-%02hhX%02hhX%02hhX%02hhX%02hhX%02hhX}",
		guid.Data1, guid.Data2, guid.Data3,
		guid.Data4[0], guid.Data4[1], guid.Data4[2], guid.Data4[3],
		guid.Data4[4], guid.Data4[5], guid.Data4[6], guid.Data4[7]);
	result = buff;
	return result;
}

std::string getChangString(DWORD newConnectivity);

void NetConnNotify::OnNetConnChangeCallback(GUID connectionId, DWORD newConnectivity)
{
	LOG(MYEVENT_NETCONN, "%hs : %hs", guid_to_string(connectionId).c_str(), getChangString(newConnectivity).c_str());
}

std::string getChangString(DWORD newConnectivity)
{
	std::string strReason;

	//DISCONNECTED = 0,
	//IPV4_NOTRAFFIC = 0x1,
	//IPV6_NOTRAFFIC = 0x2,
	//IPV4_SUBNET = 0x10,
	//IPV4_LOCALNETWORK = 0x20,
	//IPV4_INTERNET = 0x40,
	//IPV6_SUBNET = 0x100,
	//IPV6_LOCALNETWORK = 0x200,
	//IPV6_INTERNET = 0x400
	if (newConnectivity == 0)
	{
		strReason += ("DISCONNECTED");
	}
	else
	{
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV4_NOTRAFFIC) ? ("IPV4_NOTRAFFIC | ") : ("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV6_NOTRAFFIC) ? ("IPV6_NOTRAFFIC | ") : ("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV4_SUBNET) ? ("IPV4_SUBNET | ") : ("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV4_LOCALNETWORK) ? ("IPV4_LOCALNETWORK | ") : ("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV4_INTERNET) ? ("IPV4_INTERNET | ") : ("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV6_SUBNET) ? ("IPV6_SUBNET | ") : ("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV6_LOCALNETWORK) ? ("IPV6_LOCALNETWORK | ") : ("");
		strReason += (newConnectivity & NLM_CONNECTIVITY_IPV6_INTERNET) ? ("IPV6_INTERNET | ") : ("");
	}

	return strReason;
}
