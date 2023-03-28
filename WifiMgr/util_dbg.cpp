#include "pch.h"
#include "util_dbg.h"
#include <tchar.h>

DWORD g_nLogLevel = 1;
void CMyDbg::WriteLog(DWORD level, LPCTSTR fmt, ...)
{
    if (level < g_nLogLevel)
        return;

    va_list args;
    va_start(args, fmt);                 
    int len = _vsctprintf(fmt, args);	// _vsctprintf doesn't count terminating '\0'
    if (len == -1)
    {
        OutputDebugString(_T("_vsctprintf() error!"));
        va_end(args);   
        return;
    }
    len = len + 1; //_vsctprintf doesn't count terminating '\0'

    TCHAR* buf = (TCHAR*)malloc(len * sizeof(TCHAR));
    if (NULL != buf)
    {
        _vstprintf_s(buf, len, fmt, args); 

        OutputDebugString(buf);

        free(buf);
    }

    va_end(args);     
}

