#include "LogFile.h"

#include "ModFiles.h"
#include "utils/prettyprint.h"
#include <Windows.h>
#include <ctime>
#include <cstdio>
#include <string>
#include <cstdarg>

// This file is an implementation of ECMA-48
// IAT rerouting for logging, chosen because it is similar to the python logging library

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

namespace LogFile {
	constexpr const char*	RUNTIME_STDIO	= "api-ms-win-crt-stdio";
	constexpr const char*	PRINT			= "__stdio_common_vfprintf";
	constexpr const char*	PRINT_WIDE		= "__stdio_common_vfwprintf";
	constexpr size_t		SECRET_START	= 2;
	constexpr size_t		SECRET_END		= 4;
	constexpr const char*	SECRET_GAP		= "\xE2\x80\xA6";
	constexpr const char*	SECRET_HIDDEN	= "***";

	typedef int (__cdecl PrintType)(unsigned __int64 Options, FILE* Stream, const char* Format, _locale_t Locale, va_list Args);
	typedef int (__cdecl PrintWideType)(unsigned __int64 Options, FILE* Stream, const wchar_t* Format, _locale_t Locale, va_list Args);

	static HANDLE			File			= INVALID_HANDLE_VALUE;
	static PrintType*		RealPrint		= nullptr;
	static PrintWideType*	RealPrintWide	= nullptr;
	static thread_local bool	bConsoleOnly	= false;

	void Write(const std::string& Text)
	{
		std::string Plain;
		Plain.reserve(Text.size());

		for (size_t i = 0; i < Text.size(); i++)
		{
			if (Text[i] == '\x1b' && i + 1 < Text.size() && Text[i + 1] == '[')
			{
				i += 2;

				while (i < Text.size() && !(Text[i] >= '@' && Text[i] <= '~'))
					i++;

				continue;
			}

			Plain += Text[i];
		}

		if (Plain.empty() || File == INVALID_HANDLE_VALUE)
			return;

		DWORD Written = 0;
		WriteFile(File, Plain.data(), (DWORD)Plain.size(), &Written, nullptr);
	}

	std::string toUtf8(const std::wstring& Wide)
	{
		int Size = WideCharToMultiByte(CP_UTF8, 0, Wide.c_str(), (int)Wide.size(), nullptr, 0, nullptr, nullptr);
		if (Size <= 0)
			return "";

		std::string Text(Size, '\0');
		WideCharToMultiByte(CP_UTF8, 0, Wide.c_str(), (int)Wide.size(), &Text[0], Size, nullptr, nullptr);
		return Text;
	}

	bool IsConsoleStream(FILE* Stream)
	{
		return (Stream == stdout || Stream == stderr) && !bConsoleOnly;
	}

	bool IsFileOnly(FILE* Stream)
	{
		return (Stream == stdout || Stream == stderr) && !PrintGate::ToConsole();
	}

	int __cdecl ClonePrint(unsigned __int64 Options, FILE* Stream, const char* Format, _locale_t Locale, va_list Args)
	{
		if (IsConsoleStream(Stream))
		{
			va_list Copy;
			va_copy(Copy, Args);
			int Length = _vscprintf(Format, Copy);
			va_end(Copy);
			if (Length > 0)
			{
				std::string Text(Length, '\0');
				va_copy(Copy, Args);
				vsnprintf(&Text[0], Text.size() + 1, Format, Copy);
				va_end(Copy);
				Write(Text);
			}
		}

		if (IsFileOnly(Stream))
			return 0;

		return RealPrint(Options, Stream, Format, Locale, Args);
	}

	int __cdecl ClonePrintWide(unsigned __int64 Options, FILE* Stream, const wchar_t* Format, _locale_t Locale, va_list Args)
	{
		if (IsConsoleStream(Stream))
		{
			va_list Copy;
			va_copy(Copy, Args);
			int Length = _vscwprintf(Format, Copy);
			va_end(Copy);
			if (Length > 0)
			{
				std::wstring Wide(Length, L'\0');
				va_copy(Copy, Args);
				_vsnwprintf_s(&Wide[0], Wide.size() + 1, _TRUNCATE, Format, Copy);
				va_end(Copy);
				Write(toUtf8(Wide));
			}
		}

		if (IsFileOnly(Stream))
			return 0;

		return RealPrintWide(Options, Stream, Format, Locale, Args);
	}

	bool Redirect(const char* Function, void* Clone, void** Real)
	{
		BYTE* Base = (BYTE*)&__ImageBase;
		IMAGE_NT_HEADERS* Nt = (IMAGE_NT_HEADERS*)(Base + __ImageBase.e_lfanew);
		const IMAGE_DATA_DIRECTORY& Imports = Nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
		if (!Imports.VirtualAddress)
			return false;

		for (IMAGE_IMPORT_DESCRIPTOR* Library = (IMAGE_IMPORT_DESCRIPTOR*)(Base + Imports.VirtualAddress); Library->Name; Library++)
		{
			if (_strnicmp((const char*)(Base + Library->Name), RUNTIME_STDIO, strlen(RUNTIME_STDIO)) != 0)
				continue;

			IMAGE_THUNK_DATA* Names = (IMAGE_THUNK_DATA*)(Base + Library->OriginalFirstThunk);

			IMAGE_THUNK_DATA* Addresses = (IMAGE_THUNK_DATA*)(Base + Library->FirstThunk);

			for (; Names->u1.AddressOfData; Names++, Addresses++)
			{
				if (IMAGE_SNAP_BY_ORDINAL(Names->u1.Ordinal))
					continue;

				IMAGE_IMPORT_BY_NAME* Import = (IMAGE_IMPORT_BY_NAME*)(Base + Names->u1.AddressOfData);
				if (strcmp((const char*)Import->Name, Function) != 0)
					continue;

				DWORD Protection = 0;
				if (!VirtualProtect(&Addresses->u1.Function, sizeof(void*), PAGE_READWRITE, &Protection))
					return false;

				*Real = (void*)Addresses->u1.Function;
				Addresses->u1.Function = (ULONG_PTR)Clone;
				VirtualProtect(&Addresses->u1.Function, sizeof(void*), Protection, &Protection);
				return true;
			}
		}

		return false;
	}

	std::string FilePath()
	{
		char Exe[MAX_PATH] = {};
		GetModuleFileNameA(nullptr, Exe, MAX_PATH);
		std::string Folder = Exe;
		Folder = Folder.substr(0, Folder.find_last_of("\\/") + 1);
		return Folder + ModFiles::Log();
	}

	bool Start()
	{
		if (File != INVALID_HANDLE_VALUE)
			return true;

		File = CreateFileA(FilePath().c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (File == INVALID_HANDLE_VALUE)
			return false;

		char Header[64];

		time_t Now = time(nullptr);
		snprintf(Header, sizeof(Header), "Logging Started - %s", ctime(&Now));
		Write(Header);
		Redirect(PRINT, (void*)ClonePrint, (void**)&RealPrint);
		Redirect(PRINT_WIDE, (void*)ClonePrintWide, (void**)&RealPrintWide);
		return RealPrint != nullptr;
	}

	std::string Masked(const std::string& Value)
	{
		if (Value.size() <= SECRET_START + SECRET_END)
			return SECRET_HIDDEN;

		return Value.substr(0, SECRET_START) + SECRET_GAP + Value.substr(Value.size() - SECRET_END);
	}

	std::string Masked(const std::wstring& Value)
	{
		if (Value.size() <= SECRET_START + SECRET_END)
			return SECRET_HIDDEN;

		return toUtf8(Value.substr(0, SECRET_START)) + SECRET_GAP + toUtf8(Value.substr(Value.size() - SECRET_END));
	}
}

void printfSecret(const char* Label, const char* Value)
{
	std::string Text;
	if (Value)
		Text = Value;

	LogFile::Write(std::string(Label) + LogFile::Masked(Text) + "\n");
	LogFile::bConsoleOnly = true;
	printf("%s%s\n", Label, Text.c_str());
	LogFile::bConsoleOnly = false;
}

void printfSecret(const char* Label, const wchar_t* Value)
{
	std::wstring Text;
	if (Value)
		Text = Value;

	LogFile::Write(std::string(Label) + LogFile::Masked(Text) + "\n");
	LogFile::bConsoleOnly = true;
	printf("%s%ls\n", Label, Text.c_str());
	LogFile::bConsoleOnly = false;
}
