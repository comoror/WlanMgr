#include "pch.h"
#include "util_string.h"

std::string util_string::wstring2utf8string(const std::wstring& str)
{
	static std::wstring_convert<std::codecvt_utf8<wchar_t> > strCnv;
	try
	{
		return strCnv.to_bytes(str);
	}
	catch (...)
	{

	}
	return "convert-fail";
}

std::wstring util_string::utf8string2wstring(const std::string& str)
{
	static std::wstring_convert< std::codecvt_utf8<wchar_t> > strCnv;

	try
	{
		return strCnv.from_bytes(str);
	}
	catch (...)
	{

	}

	try
	{
		return string2wstring(str);
	}
	catch (...)
	{

	}

	return L"convert-fail";
}

std::string util_string::wstring2string(const std::wstring& wstr)
{
	std::string strRet = "";
	CHAR* pszBuf = NULL;
	try
	{
		int cchChar = WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), -1, NULL, 0, NULL, NULL);
		if (cchChar > 0)
		{
			pszBuf = (CHAR*)malloc(cchChar * sizeof(CHAR));
			if (pszBuf)
			{
				memset(pszBuf, 0, cchChar * sizeof(CHAR));
				WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), -1, pszBuf, cchChar, NULL, NULL);
				strRet = std::string(pszBuf);
			}
		}
	}
	catch (...)
	{

	}
	if (pszBuf)
	{
		free(pszBuf);
		pszBuf = NULL;
	}
	return strRet;
}

std::wstring util_string::string2wstring(const std::string& str)
{
	std::wstring wstrRet = L"";
	WCHAR* pwszBuf = NULL;
	try
	{
		int cchWideChar = MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, NULL, 0);
		if (cchWideChar > 0)
		{
			pwszBuf = (WCHAR*)malloc(cchWideChar * sizeof(WCHAR));
			if (pwszBuf)
			{
				memset(pwszBuf, 0, cchWideChar * sizeof(WCHAR));
				MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, pwszBuf, cchWideChar);
				wstrRet = std::wstring(pwszBuf);
			}
		}
	}
	catch (...)
	{

	}
	if (pwszBuf)
	{
		free(pwszBuf);
		pwszBuf = NULL;
	}
	return wstrRet;
}

std::vector<std::string> util_string::explode(std::string const& s, char delim)
{
	std::vector<std::string> result;
	std::istringstream iss(s);

	for (std::string token; std::getline(iss, token, delim);)
	{
		result.push_back(std::move(token));
	}

	return result;
}

std::string& util_string::trim(std::string& s)
{
	if (s.empty())
	{
		return s;
	}

	s.erase(0, s.find_first_not_of(" "));
	s.erase(s.find_last_not_of(" ") + 1);
	return s;
}

std::string& util_string::replace_with(std::string& str, const std::string& oldsubstr, const std::string& newsubstr)
{
	size_t offset = 0;
	while ((offset = str.find(oldsubstr)) != std::string::npos)
	{
		str.replace(offset, oldsubstr.length(), newsubstr);
		offset += oldsubstr.length();
	};

	return str;
}

std::string util_string::guid_to_string(GUID guid)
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

bool util_string::is_utf8string(std::string str)
{
	static std::wstring_convert< std::codecvt_utf8<wchar_t> > strCnv;

	try
	{
		strCnv.from_bytes(str);
	}
	catch (...)
	{
		return false;
	}
	return true;
}

std::string util_string::get_utf8ssid(DOT11_SSID ssid)
{
	std::string utf8ssid((char*)ssid.ucSSID, ssid.uSSIDLength);
	if (!util_string::is_utf8string(utf8ssid))
	{
		std::wstring wstr = util_string::string2wstring(utf8ssid);
		utf8ssid = util_string::wstring2utf8string(wstr);
	}
	return utf8ssid;
}

