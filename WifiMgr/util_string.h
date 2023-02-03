#pragma once

#include <codecvt>
#include <sstream>
#include <vector>

namespace util_string {

	// string的编码方式为utf8，则采用：
	std::string wstring2utf8string(const std::wstring& str);

	std::wstring utf8string2wstring(const std::string& str);

	// string的编码方式为除utf8外的其它编码方式，可采用：
	std::string wstring2string(const std::wstring& str, const std::string& locale);//locale = "chs"或"zh-cn"

	std::wstring string2wstring(const std::string& str, const std::string& locale);

	std::vector<std::string> explode(std::string const& s, char delim);

	std::string& trim(std::string& s);

	std::string& replace_with(std::string& str, const std::string& oldsubstr, const std::string& newsubstr);

	std::string guid_to_string(GUID guid);
};
