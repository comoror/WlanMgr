#include "pch.h"
#include "util_dbg.h"
#include <tchar.h>

DWORD g_nLogLevel = 1;
void CMyDbg::WriteLog(DWORD level, LPCTSTR fmt, ...)
{
    if (level < g_nLogLevel)
        return;

    va_list args;
    va_start(args, fmt);                 //解析：根据参数 fmt 的地址，获取 fmt 后面参数的地址，并保存在 args 指针变量中。
    int len = _vsctprintf(fmt, args);	// _vsctprintf doesn't count terminating '\0'
    if (len == -1)
    {
        OutputDebugString(_T("_vsctprintf() error!"));
        va_end(args);    //释放：释放 args 指针，
        return;
    }
    len = len + 1; //_vsctprintf doesn't count terminating '\0'

    TCHAR* buf = (TCHAR*)malloc(len * sizeof(TCHAR));
    if (NULL != buf)
    {
        _vstprintf_s(buf, len, fmt, args); //打印：解析后的变参列表，直接传递给 vprintf 函数，实现打印功能。

        OutputDebugString(buf);

        free(buf);
    }

    va_end(args);      //释放：释放 args 指针，
}
