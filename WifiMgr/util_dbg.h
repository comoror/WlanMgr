#pragma once

#define LEVEL_TRACE		0

#define LOG_TRACE(fmt, ...) CMyDbg::WriteLog(LEVEL_TRACE, TEXT("[%hs](%d)" fmt "\n"),__FUNCTION__, __LINE__, __VA_ARGS__)

namespace CMyDbg
{
	void WriteLog(int level, LPCTSTR format, ...);
};

