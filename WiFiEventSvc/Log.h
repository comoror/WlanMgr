#pragma once

#define MYEVENT_SESSION		1
#define MYEVENT_WLAN		2
#define MYEVENT_NETCONN		3
#define MYEVENT_POWER		4

#define LOG(eventType, fmt, ...)	Log::WriteLog(eventType, fmt, __VA_ARGS__)

namespace Log
{
	void Init();
	void WriteLog(DWORD type, LPCSTR fmt, ...);
};

