#include "AppSettings.h"

#include "sdk/core/StateFile.h"
#include <Windows.h>

eAppSettingsManager*	AppSettingsMgr		= new eAppSettingsManager();
eFirstRunManager*		FirstRunMgr			= new eFirstRunManager;

DWORD WINAPI PaidModWarningThread(LPVOID)
{
	MessageBoxA(0, "Please note that MK12TTH is a free modding tool that is meant to be used with free content.\nIf you have paid for anything, ask for a refund.", "MK12TTH Installed", MB_ICONEXCLAMATION);
	return 0;
}

void eFirstRunManager::Init()
{
	ini = new CIniReader((char*)StateFile::FileName());

	bPaidModWarned				= ini->ReadBoolean	("FirstRun",			"bPaidModWarned",			false);

	if (!bPaidModWarned)
	{
		Save();
		CreateThread(NULL, 0, PaidModWarningThread, NULL, 0, NULL);
	}
}

void eFirstRunManager::Save()
{
	ini->WriteBoolean("FirstRun", "bPaidModWarned", true);
}

void eAppSettingsManager::Init()
{
	CIniReader ini("");

	// Settings
	szGameVer					= ini.ReadString	("Settings",			"szGameVer",				"0.103");
	szModLoader					= ini.ReadString	("Settings",			"szModLoader",				"Kernel32.CreateFileW");
	szAntiCheatEngine			= ini.ReadString	("Settings",			"szAntiCheatEngine",		"User32.EnumChildWindows");
	szCurlSetOpt				= ini.ReadString	("Settings",			"szCurlSetOpt",				"libcurl.curl_easy_setopt");
	szCurlPerform				= ini.ReadString	("Settings",			"szCurlPerform",			"libcurl.curl_easy_perform");
	bEnableKeyboardHotkeys		= ini.ReadBoolean	("Settings",			"bEnableKeyboardHotkeys",	true);
	// Patches
	szFloydTowerMode			= ini.ReadString	("Patches",				"szFloydTowerMode",			"Game");
	bFloydTowerFromGame			= _stricmp(szFloydTowerMode.c_str(), "Calculated") != 0;

	// Patterns
	pSecretFightCondPat			= ini.ReadString	("Patterns.Floyd",		"pSecretFightCondPat",		"");
	pGetChallengesFromHash		= ini.ReadString	("Patterns.Floyd",		"pGetChallengesFromHash",	"");
	pGetFloydHashInputString	= ini.ReadString	("Patterns.Floyd",		"pGetFloydHashInputString",	"");
	pGetFloydHashInputString2	= ini.ReadString	("Patterns.Floyd",		"pGetFloydHashInputString2", "");
	pGetTacoHashInputString		= ini.ReadString	("Patterns.Floyd",		"pGetTacoHashInputString",	"");
	pGetTacoSchedule			= ini.ReadString	("Patterns.Floyd",		"pGetTacoSchedule",			"");
	pTowersSetup				= ini.ReadString	("Patterns.Floyd",		"pTowersSetup",				"");
	pGetFloydVictories			= ini.ReadString	("Patterns.Floyd",		"pGetFloydVictories",		"");
	pGetStatsContainer			= ini.ReadString	("Patterns.Floyd",		"pGetStatsContainer",		"");
	pGetProfileStat				= ini.ReadString	("Patterns.Floyd",		"pGetProfileStat",			"");
	pGetProfileStatBits			= ini.ReadString	("Patterns.Floyd",		"pGetProfileStatBits",		"");
	pFloydSeed					= ini.ReadString	("Patterns.Floyd",		"pFloydSeed",				"");
	pFloydLevel					= ini.ReadString	("Patterns.Floyd",		"pFloydLevel",				"");
	pFloydLevelSession			= ini.ReadString	("Patterns.Floyd",		"pFloydLevelSession",		"");
	pFloydRetries				= ini.ReadString	("Patterns.Floyd",		"pFloydRetries",			"");
	pMapModeGetProfile			= ini.ReadString	("Patterns.Floyd",		"pMapModeGetProfile",		"");
	pStatSet					= ini.ReadString	("Patterns.Floyd",		"pStatSet",					"");

	// Keybinds
	hkMenu						= ini.ReadString	("Keybinds",			"hkMenu",					"F1");
	hkInfo						= ini.ReadString	("Keybinds",			"hkInfo",					"TAB");
	hkCheats					= ini.ReadString	("Keybinds",			"hkCheats",					"F12");
}
