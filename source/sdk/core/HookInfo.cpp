#include "HookInfo.h"

#include <cwchar>
#include <string>
#include <cstdarg>

const wchar_t* HookText(const wchar_t* format, ...)
{
	va_list args;
	va_start(args, format);
	int length = _vscwprintf(format, args);
	va_end(args);
	if (length < 0)
		return L"";

	std::wstring* text = new std::wstring(length, L'\0');
	va_start(args, format);
	_vsnwprintf_s(&(*text)[0], text->size() + 1, _TRUNCATE, format, args);
	va_end(args);
	return text->c_str();
}
