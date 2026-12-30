#include "TextUtils.h"

#include <Windows.h>

const char* ListSeparator(size_t index, size_t count)
{
	if (index == 0)
		return "";

	if (index < count - 1)
		return ", ";

	if (count == 2)
		return " and ";

	return ", and ";
}

std::string JoinNames(const std::vector<std::string>& names)
{
	std::string text;
	for (size_t i = 0; i < names.size(); i++)
		text += ListSeparator(i, names.size()) + names[i];

	return text;
}

std::wstring JoinNames(const std::vector<std::wstring>& names)
{
	std::wstring text;
	for (size_t i = 0; i < names.size(); i++)
	{
		std::string separator = ListSeparator(i, names.size());
		text += std::wstring(separator.begin(), separator.end()) + names[i];
	}

	return text;
}

std::string Narrow(const std::wstring& text)
{
	int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0, nullptr, nullptr);
	std::string out(size, '\0');
	if (size > 0)
		WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), &out[0], size, nullptr, nullptr);

	return out;
}

std::wstring Widen(const std::string& text)
{
	int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0);
	std::wstring out(size, L'\0');
	if (size > 0)
		MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), &out[0], size);

	return out;
}
