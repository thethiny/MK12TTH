#pragma once
#include <cstdint>

struct SdkHookInfo {
	const char*		szName;
	const wchar_t*	szWideName;
	const char*		szVersion;
	const char*		szPluginTab;
	const char*		szConsoleTitle;
	const char*		szMaintainer;
	const char*		szStateFile;
	const char*		szLogFile;

	const wchar_t*	szModRoot;
	const wchar_t*	szModStateKeyPrefix;
	const wchar_t*	szModConfigInPak;
	const char*		szStringSwapFile;

	const wchar_t*	szTextTable;
	const wchar_t*	szTextKeyPrefix;
	const wchar_t*	szSettingsTab;
	int32_t			settingsTabOrder;
	int32_t			firstOptionId;

	const wchar_t*	szMainMenuEntry;
	const wchar_t*	szMainMenuDescription;
	int32_t			mainMenuEntryId;
	const wchar_t*	szPauseEntry;
	const wchar_t*	szButtonId;
	const wchar_t*	szRestartScript;
};

extern const SdkHookInfo HookInfo;

const wchar_t* HookText(const wchar_t* format, ...);
