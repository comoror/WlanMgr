#include <Windows.h>
#include <thread>
#include "Log.h"

static char g_filename[1024] = { 0 };

VOID Log2File(SYSTEMTIME ct, DWORD eventType, CHAR* info)
{
    char buf[1024];

    FILE* f = NULL;
    errno_t err = fopen_s(&f, g_filename, "a");
    if (err != 0 || f == NULL)
    {
        if (info)
        {
            free(info);
            info = NULL;
        }
        return;
    }

    char typeBuf[64] = { 0 };
    if (eventType == MYEVENT_SESSION)
    {
        strcpy_s(typeBuf, "session_change");
    }
    else if (eventType == MYEVENT_NETCONN)
    {
        strcpy_s(typeBuf, "net_connectivity");
    }
    else if (eventType == MYEVENT_WLAN)
    {
        strcpy_s(typeBuf, "wlan_event");
    }
    else if (eventType == MYEVENT_POWER)
    {
        strcpy_s(typeBuf, "power_event");
    }
    else
    {
        strcpy_s(typeBuf, "unknown");
    }

    sprintf_s(buf, "%02d:%02d:%02d.%03d, %hs, %hs\n", ct.wHour, ct.wMinute, ct.wSecond, ct.wMilliseconds,
        typeBuf, info);


    fwrite(buf, 1, strlen(buf), f);
    fclose(f);
    f = NULL;


    if (info)
    {
        free(info);
        info = NULL;
    }
}

void Log::Init()
{
    SYSTEMTIME ct;
    GetLocalTime(&ct);

    sprintf_s(g_filename, "C:\\event-%04d-%02d-%02d %02d-%02d-%02d.csv", ct.wYear, ct.wMonth, ct.wDay, ct.wHour, ct.wMinute, ct.wSecond);

    FILE* f = NULL;
    errno_t err = fopen_s(&f, g_filename, "w");
    if (err != 0 || f == NULL)
    {
        return;
    }

    char buf[1024] = { 0 };
    sprintf_s(buf, "%s, %s, %s\n", "Time", "Event", "Info");
    fwrite(buf, 1, strlen(buf), f);

    fclose(f);
    f = NULL;
}

void Log::WriteLog(DWORD eventType, LPCSTR fmt, ...)
{
    SYSTEMTIME ct;
    GetLocalTime(&ct);

    va_list args;
    va_start(args, fmt);                 //解析：根据参数 fmt 的地址，获取 fmt 后面参数的地址，并保存在 args 指针变量中。
    int len = _vscprintf(fmt, args);	// _vsctprintf doesn't count terminating '\0'
    if (len == -1)
    {
        OutputDebugStringA("_vsctprintf() error!");
        va_end(args);    //释放：释放 args 指针，
        return;
    }
    len = len + 1; //_vsctprintf doesn't count terminating '\0'

    CHAR* buf = (CHAR*)malloc(len * sizeof(CHAR));
    if (NULL != buf)
    {
        vsprintf_s(buf, len, fmt, args); //打印：解析后的变参列表，直接传递给 vprintf 函数，实现打印功能。

        OutputDebugStringA(buf);

        std::thread([=]() {
            Log2File(ct, eventType, buf);
            }).detach();

        //free(buf);
    }

    va_end(args);      //释放：释放 args 指针，
}
