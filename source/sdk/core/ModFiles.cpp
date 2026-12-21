#include "ModFiles.h"

#include "HookInfo.h"
#include <string>

namespace ModFiles {
	constexpr const char*		INI_SUFFIX		= ".ini";
	constexpr const char*		STATE_SUFFIX	= "_state.ini";
	constexpr const char*		CACHE_SUFFIX	= ".cache";
	constexpr const char*		LOG_SUFFIX		= "_log.txt";
	constexpr const wchar_t*	RESTART_SUFFIX	= L"_restart.ps1";

	const char* Name()
	{
		static std::string name;
		if (name.empty())
		{
			name = HookInfo.szName;
			for (size_t i = 0; i < name.size(); i++)
				name[i] = (char)tolower((unsigned char)name[i]);
		}

		return name.c_str();
	}

	const char* Ini()
	{
		static std::string name = std::string(Name()) + INI_SUFFIX;
		return name.c_str();
	}

	const char* State()
	{
		if (HookInfo.szStateFile)
			return HookInfo.szStateFile;

		static std::string name = std::string(Name()) + STATE_SUFFIX;
		return name.c_str();
	}

	const char* Cache()
	{
		static std::string name = std::string(Name()) + CACHE_SUFFIX;
		return name.c_str();
	}

	const char* Log()
	{
		if (HookInfo.szLogFile)
			return HookInfo.szLogFile;

		static std::string name = std::string(Name()) + LOG_SUFFIX;
		return name.c_str();
	}

	const wchar_t* RestartScript()
	{
		if (HookInfo.szRestartScript)
			return HookInfo.szRestartScript;

		static std::wstring name;
		if (name.empty())
		{
			std::string narrow = Name();
			name = std::wstring(narrow.begin(), narrow.end()) + RESTART_SUFFIX;
		}

		return name.c_str();
	}
}
