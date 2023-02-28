// WiFiEventSvc.cpp : 此文件包含 "main" 函数。程序执行将在此处开始并结束。
//

#include <Windows.h>
#include <thread>
#include "Log.h"
#include "WlanNotify.h"
#include "CNetMon.h"
#include "NetConnNotify.h"

#define SERVICE_NAME	L"WiFiEventSvc"

SERVICE_STATUS      g_hStatusService;
SERVICE_STATUS_HANDLE    g_hStatusHandle;

//static HPOWERNOTIFY g_hPowerStateHandle;

VOID WINAPI      ServiceMain(DWORD dwArgc, LPTSTR* lpszArgv);

HANDLER_FUNCTION_EX ServiceHandlerEx;

DWORD DoInitialize(DWORD  dwArgc, LPTSTR* lpszArgv);
VOID DoUnInitialize();
VOID DoWork(DWORD  dwArgc, LPTSTR* lpszArgv);

INT
wmain(
    INT    Argc,
    WCHAR* Argv[]
)
{
	WCHAR wszSvcName[MAX_PATH] = SERVICE_NAME;

    SERVICE_TABLE_ENTRY ServiceTable[2];
    ServiceTable[0].lpServiceName = wszSvcName;
    ServiceTable[0].lpServiceProc = (LPSERVICE_MAIN_FUNCTION)ServiceMain;
    ServiceTable[1].lpServiceName = NULL;
    ServiceTable[1].lpServiceProc = NULL;

    StartServiceCtrlDispatcher(ServiceTable);

    return 0;
}

//服务主函数
VOID WINAPI ServiceMain(DWORD dwArgc, LPTSTR* lpszArgv)
{
	g_hStatusHandle = RegisterServiceCtrlHandlerEx(SERVICE_NAME,
		ServiceHandlerEx, NULL);
	if (g_hStatusHandle == NULL)
		return;

	// 设置一些参数
	g_hStatusService.dwServiceType = SERVICE_WIN32;
	g_hStatusService.dwCurrentState = SERVICE_START_PENDING;
	g_hStatusService.dwControlsAccepted = SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN | SERVICE_ACCEPT_POWEREVENT
		/*| SERVICE_ACCEPT_PAUSE_CONTINUE*/ | SERVICE_ACCEPT_SESSIONCHANGE;
	g_hStatusService.dwWin32ExitCode = 0;
	g_hStatusService.dwServiceSpecificExitCode = 0;
	g_hStatusService.dwCheckPoint = 0;
	g_hStatusService.dwWaitHint = 0;
	SetServiceStatus(g_hStatusHandle, &g_hStatusService);

	// 初始化操作
	DWORD dwRet = DoInitialize(dwArgc, lpszArgv);
	if (dwRet != NO_ERROR)
	{
		g_hStatusService.dwCurrentState = SERVICE_STOPPED;
		g_hStatusService.dwWin32ExitCode = dwRet;
		SetServiceStatus(g_hStatusHandle, &g_hStatusService);
		return;
	}

	// 初始化结束，报告运行状态
	g_hStatusService.dwCurrentState = SERVICE_RUNNING;
	g_hStatusService.dwCheckPoint = 0;
	g_hStatusService.dwWaitHint = 0;
	SetServiceStatus(g_hStatusHandle, &g_hStatusService);

	DoWork(dwArgc, lpszArgv);
}

//服务控制处理函数
DWORD ServiceHandlerEx(
	DWORD fdwControl,
	DWORD dwEventType,
	LPVOID lpEventData,
	LPVOID lpContext
)
{
	PWTSSESSION_NOTIFICATION pSessionNotify = NULL;

	switch (fdwControl)
	{
	case SERVICE_CONTROL_PAUSE:
		g_hStatusService.dwCurrentState = SERVICE_PAUSED;
		break;

	case SERVICE_CONTROL_CONTINUE:
		g_hStatusService.dwCurrentState = SERVICE_RUNNING;
		break;

	case SERVICE_CONTROL_STOP:
	case SERVICE_CONTROL_SHUTDOWN:
		g_hStatusService.dwCurrentState = SERVICE_STOP_PENDING;
		g_hStatusService.dwWin32ExitCode = 0;
		g_hStatusService.dwCheckPoint = 0;
		g_hStatusService.dwWaitHint = 0;
		SetServiceStatus(g_hStatusHandle, &g_hStatusService);

		DoUnInitialize();

		g_hStatusService.dwCurrentState = SERVICE_STOPPED;
		SetServiceStatus(g_hStatusHandle, &g_hStatusService);
		return NO_ERROR;

	case SERVICE_CONTROL_SESSIONCHANGE:
		pSessionNotify = (PWTSSESSION_NOTIFICATION)lpEventData;

		if (pSessionNotify)
		{
			switch (dwEventType)
			{
			case WTS_SESSION_LOGON:   //登录
			{
				LOG(MYEVENT_SESSION, "WTS_SESSION_LOGON: %d", pSessionNotify->dwSessionId);
			}
			break;
			case WTS_SESSION_LOGOFF:  //注销
			{
				LOG(MYEVENT_SESSION, "WTS_SESSION_LOGOFF: %d", pSessionNotify->dwSessionId);
			}
			break;
			case WTS_SESSION_LOCK:

				LOG(MYEVENT_SESSION, "WTS_SESSION_LOCK: %d", pSessionNotify->dwSessionId);
				break;
			case WTS_SESSION_UNLOCK:  //解锁
			{
				LOG(MYEVENT_SESSION, "WTS_SESSION_UNLOCK: %d", pSessionNotify->dwSessionId);
			}
			break;
			default:
				LOG(MYEVENT_SESSION, "SessionNotify: dwEventType(%d), dwSessionId(%d)", dwEventType, pSessionNotify->dwSessionId);
				break;
			}
		}

		return NO_ERROR;

	case SERVICE_CONTROL_POWEREVENT:
		if (dwEventType == PBT_POWERSETTINGCHANGE)
		{
			PPOWERBROADCAST_SETTING pPowerSet = (PPOWERBROADCAST_SETTING)lpEventData;
			if (pPowerSet->PowerSetting == GUID_CONSOLE_DISPLAY_STATE)
			{
				DWORD dwState = *(PDWORD)pPowerSet->Data;
				LOG(MYEVENT_POWER, "GUID_CONSOLE_DISPLAY_STATE: %d(0-off, 1-on, 2-dimmed).", dwState);
			}
			else if (pPowerSet->PowerSetting == GUID_ACDC_POWER_SOURCE)
			{
				DWORD dwState = *(PDWORD)pPowerSet->Data;
				LOG(MYEVENT_POWER, "GUID_ACDC_POWER_SOURCE: %d(0-ac, 1-battery, 2-ups).", dwState);
			}
			else if (pPowerSet->PowerSetting == GUID_POWER_SAVING_STATUS)
			{
				DWORD dwState = *(PDWORD)pPowerSet->Data;
				LOG(MYEVENT_POWER, "GUID_POWER_SAVING_STATUS: %d(0-off, 1-on).", dwState);
			}
			else if (pPowerSet->PowerSetting == GUID_LIDSWITCH_STATE_CHANGE)
			{
				DWORD dwState = *(PDWORD)pPowerSet->Data;
				LOG(MYEVENT_POWER, "GUID_LIDSWITCH_STATE_CHANGE: %d(0-close, 1-open).", dwState);
			}
		}
		else if(dwEventType == PBT_APMPOWERSTATUSCHANGE)
		{
			LOG(MYEVENT_POWER, "PBT_APMPOWERSTATUSCHANGE");
		}
		else if (dwEventType == PBT_APMSUSPEND)
		{
			LOG(MYEVENT_POWER, "PBT_APMSUSPEND");
		}
		else if (dwEventType == PBT_APMRESUMESUSPEND)
		{
			LOG(MYEVENT_POWER, "PBT_APMRESUMESUSPEND");
		}
		else if (dwEventType == PBT_APMRESUMEAUTOMATIC)
		{
			LOG(MYEVENT_POWER, "PBT_APMRESUMEAUTOMATIC");
		}
		else
		{
			LOG(MYEVENT_POWER, "PBT_APMPOWERSTATUSCHANGE : %d.", dwEventType);
		}
		break;
	default:
		return ERROR_CALL_NOT_IMPLEMENTED;
	}

	SetServiceStatus(g_hStatusHandle, &g_hStatusService);
	return NO_ERROR;
}

static CNetMon& InstanceOfNetworkMonitor()
{
	static CNetMon instance;
	return instance;
}

HPOWERNOTIFY g_hPowerNotify = NULL;

// 执行一些初始化过程
DWORD DoInitialize(DWORD  dwArgc, LPTSTR* lpszArgv)
{
	Log::Init();
	WlanNotify::RegisteCallback(true, NULL);
	InstanceOfNetworkMonitor().RegisteCallback((NETCONN_CHANGE_CALLBACK)NetConnNotify::OnNetConnChangeCallback);

	g_hPowerNotify = RegisterPowerSettingNotification(g_hStatusHandle, &GUID_LIDSWITCH_STATE_CHANGE, DEVICE_NOTIFY_SERVICE_HANDLE);
	return S_OK;
}

VOID DoUnInitialize()
{
	if (g_hPowerNotify)
	{
		UnregisterPowerSettingNotification(g_hPowerNotify);
	}

	WlanNotify::RegisteCallback(false, NULL);
	InstanceOfNetworkMonitor().UnRegisteCallback();
}

VOID DoWork(DWORD  dwArgc, LPTSTR* lpszArgv)
{
}

