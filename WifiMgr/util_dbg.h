#pragma once

#define LEVEL_TRACE		0
#define LEVEL_INFO		1
#define LEVEL_ERROR		1

#define DBG_OUT(fmt, ...) CMyDbg::WriteLog(LEVEL_TRACE, TEXT("[%hs](%d)" fmt "\n"),__FUNCTION__, __LINE__, __VA_ARGS__)
#define LOG_INFO(fmt, ...)	CMyDbg::WriteLog(LEVEL_INFO, TEXT("[%hs](%d)" fmt "\n"),__FUNCTION__, __LINE__, __VA_ARGS__)
#define LOG_ERROR(fmt, ...) CMyDbg::WriteLog(LEVEL_ERROR, TEXT("[%hs](%d)" fmt "\n"),__FUNCTION__, __LINE__, __VA_ARGS__)

namespace CMyDbg
{
	void WriteLog(int level, LPCTSTR format, ...);
};

