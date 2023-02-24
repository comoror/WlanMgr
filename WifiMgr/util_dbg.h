#pragma once

#define LEVEL_TRACE		0
#define LEVEL_INFO		1
#define LEVEL_ERROR		2

#define DBG_TRACE(fmt, ...) CMyDbg::WriteLog(LEVEL_TRACE, TEXT("[WlanMgr]%hs(%d)!" fmt "\n"),__FUNCTION__, __LINE__, __VA_ARGS__)
#define DBG_INFO(fmt, ...)	CMyDbg::WriteLog(LEVEL_INFO, TEXT("[WlanMgr]%hs(%d)!" fmt "\n"),__FUNCTION__, __LINE__, __VA_ARGS__)
#define DBG_ERROR(fmt, ...) CMyDbg::WriteLog(LEVEL_ERROR, TEXT("[WlanMgr]%hs(%d)!" fmt "\n"),__FUNCTION__, __LINE__, __VA_ARGS__)

namespace CMyDbg
{
	void WriteLog(DWORD level, LPCTSTR format, ...);
};

