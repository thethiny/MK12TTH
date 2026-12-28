#include "GamePatterns.h"

#include "sdk/core/IniReader.h"

eGamePatternsManager*	PatternsMgr			= new eGamePatternsManager();

void eGamePatternsManager::Init()
{
	CIniReader ini("");

	// Patterns
	pPakTocCheck				= ini.ReadString	("Patterns",			"pPakTocCheck",				"");
	pUNameObjGetPat				= ini.ReadString	("Patterns",			"pUNameObjGetPat",			"");
	pFPathLoadPat				= ini.ReadString	("Patterns",			"pFPathLoadPat",			"");
	pFPath2LoadPat				= ini.ReadString	("Patterns",			"pFPath2LoadPat",			"");
	pFPathCLoadPat				= ini.ReadString	("Patterns",			"pFPathCLoadPat",			"");
	pEndpointLoader				= ini.ReadString	("Patterns",			"pEndpointLoader",			"");
	pProfileGetter				= ini.ReadString	("Patterns",			"pProfileGetter",			"");
	pOnlineSubsystem			= ini.ReadString	("Patterns",			"pOnlineSubsystem",			"");
	pOnlineCheck				= ini.ReadString	("Patterns",			"pOnlineCheck",				"");
	pAuthToken					= ini.ReadString	("Patterns",			"pAuthToken",				"");
	// Curl
	pCurlSetOpt					= ini.ReadString	("Patterns.Curl",		"pCurlSetOpt",				"");
	pCurlMultiAddHandle			= ini.ReadString	("Patterns.Curl",		"pCurlMultiAddHandle",		"");
	pCurlMultiInfoRead			= ini.ReadString	("Patterns.Curl",		"pCurlMultiInfoRead",		"");
	// Build
	pPlatformSteam				= ini.ReadString	("Patterns.Build",		"pPlatformSteam",			"");
	pPlatformEpic				= ini.ReadString	("Patterns.Build",		"pPlatformEpic",			"");
	pPlatformXbox				= ini.ReadString	("Patterns.Build",		"pPlatformXbox",			"");
	pPakKeyFirst				= ini.ReadString	("Patterns.Build",		"pPakKeyFirst",				"");
	pPakKeySecond				= ini.ReadString	("Patterns.Build",		"pPakKeySecond",			"");
	pPakKeyThird				= ini.ReadString	("Patterns.Build",		"pPakKeyThird",				"");
	// Version
	pNRSClientVersion			= ini.ReadString	("Patterns.Version",	"pNRSClientVersion",		"");
	pBuildVersion				= ini.ReadString	("Patterns.Version",	"pBuildVersion",			"");
	pBuildDate					= ini.ReadString	("Patterns.Version",	"pBuildDate",				"");
	pChangelist					= ini.ReadString	("Patterns.Version",	"pChangelist",				"");
	// Main Menu
	pAttractModeIdle			= ini.ReadString	("Patterns.MainMenu",	"pAttractModeIdle",			"");
	pAttractModeLimit			= ini.ReadString	("Patterns.MainMenu",	"pAttractModeLimit",			"");
	pFindScript					= ini.ReadString	("Patterns.MainMenu",	"pFindScript",				"");
	pKeepRunning				= ini.ReadString	("Patterns.MainMenu",	"pKeepRunning",				"");
	pFocusLost					= ini.ReadString	("Patterns.MainMenu",	"pFocusLost",				"");
	pFocusLostPause				= ini.ReadString	("Patterns.MainMenu",	"pFocusLostPause",			"");
	pBootWaitFirst				= ini.ReadString	("Patterns.MainMenu",	"pBootWaitFirst",			"");
	pBootWaitSecond				= ini.ReadString	("Patterns.MainMenu",	"pBootWaitSecond",			"");
	pBootWaitThird				= ini.ReadString	("Patterns.MainMenu",	"pBootWaitThird",			"");
	pBootStudioLogos			= ini.ReadString	("Patterns.MainMenu",	"pBootStudioLogos",			"");
	pBootMovieSkip				= ini.ReadString	("Patterns.MainMenu",	"pBootMovieSkip",			"");
	// Announcer
	pAnnouncerReroll			= ini.ReadString	("Patterns.Announcer",	"pAnnouncerReroll",			"");
	pAnnouncerMenuApply			= ini.ReadString	("Patterns.Announcer",	"pAnnouncerMenuApply",		"");
	pApplyAnnouncer				= ini.ReadString	("Patterns.Announcer",	"pApplyAnnouncer",			"");
	pEngineNameConstruct		= ini.ReadString	("Patterns.Announcer",	"pEngineNameConstruct",		"");
	pGetCurrentMission			= ini.ReadString	("Patterns.Announcer",	"pGetCurrentMission",		"");
	pGetTeam					= ini.ReadString	("Patterns.Announcer",	"pGetTeam",					"");
	pGetTeamDefinitions			= ini.ReadString	("Patterns.Announcer",	"pGetTeamDefinitions",		"");
	pFightStartupCall			= ini.ReadString	("Patterns.Announcer",	"pFightStartupCall",		"");
	pFightStartupCallCpu		= ini.ReadString	("Patterns.Announcer",	"pFightStartupCallCpu",		"");
	// Message Box
	pTextFromString				= ini.ReadString	("Patterns.MessageBox",	"pTextFromString",			"");
	pFindText					= ini.ReadString	("Patterns.MessageBox",	"pFindText",				"");
	pMessageBoxConstruct		= ini.ReadString	("Patterns.MessageBox",	"pMessageBoxConstruct",		"");
	pMessageBoxSetTitle			= ini.ReadString	("Patterns.MessageBox",	"pMessageBoxSetTitle",		"");
	pMessageBoxAddButton		= ini.ReadString	("Patterns.MessageBox",	"pMessageBoxAddButton",		"");
	pMessageBoxShow				= ini.ReadString	("Patterns.MessageBox",	"pMessageBoxShow",			"");
	pMessageBoxClose			= ini.ReadString	("Patterns.MessageBox",	"pMessageBoxClose",			"");
	pMessageBoxDestruct			= ini.ReadString	("Patterns.MessageBox",	"pMessageBoxDestruct",		"");
	pPlayerInputPressed			= ini.ReadString	("Patterns.MessageBox",	"pPlayerInputPressed",		"");
	pPlayerInputUpdate			= ini.ReadString	("Patterns.MessageBox",	"pPlayerInputUpdate",		"");
	pToastDriverCall			= ini.ReadString	("Patterns.MessageBox",	"pToastDriverCall",			"");
	pToastEnqueue				= ini.ReadString	("Patterns.MessageBox",	"pToastEnqueue",			"");
	pRealloc					= ini.ReadString	("Patterns.MessageBox",	"pRealloc",					"");
	pLocalPlayerInfo			= ini.ReadString	("Patterns.MessageBox",	"pLocalPlayerInfo",			"");
	pLocalPlayerPlayer			= ini.ReadString	("Patterns.MessageBox",	"pLocalPlayerPlayer",		"");
	pMessageBoxCallback			= ini.ReadString	("Patterns.MessageBox",	"pMessageBoxCallback",		"");
	// Game State
	pMainLoop					= ini.ReadString	("Patterns.GameState",	"pMainLoop",				"");
	pFrameTick					= ini.ReadString	("Patterns.GameState",	"pFrameTick",				"");
	pOnlineModeCheck			= ini.ReadString	("Patterns.GameState",	"pOnlineModeCheck",			"");
	pModeManagerGetter			= ini.ReadString	("Patterns.GameState",	"pModeManagerGetter",		"");
	pGamePhaseSetter			= ini.ReadString	("Patterns.GameState",	"pGamePhaseSetter",			"");
	// Settings Screen
	pSettingsBuildTabs			= ini.ReadString	("Patterns.SettingsScreen",	"pSettingsBuildTabs",		"");
	pSettingsCopyTabs			= ini.ReadString	("Patterns.SettingsScreen",	"pSettingsCopyTabs",		"");
	pMenuEntryConstruct			= ini.ReadString	("Patterns.SettingsScreen",	"pMenuEntryConstruct",		"");
	pSettingsTabConstruct		= ini.ReadString	("Patterns.SettingsScreen",	"pSettingsTabConstruct",	"");
	pSettingsTabDestruct		= ini.ReadString	("Patterns.SettingsScreen",	"pSettingsTabDestruct",		"");
	pGrowArray					= ini.ReadString	("Patterns.SettingsScreen",	"pGrowArray",				"");
	pStringReserve				= ini.ReadString	("Patterns.SettingsScreen",	"pStringReserve",			"");
	pFindTextPlatform			= ini.ReadString	("Patterns.SettingsScreen",	"pFindTextPlatform",		"");
	pMemoryFree					= ini.ReadString	("Patterns.SettingsScreen",	"pMemoryFree",				"");
	pMainMenuCopyTabs			= ini.ReadString	("Patterns.SettingsScreen",	"pMainMenuCopyTabs",		"");
	pSettingsVersionText		= ini.ReadString	("Patterns.SettingsScreen",	"pSettingsVersionText",	"");
	pSettingsRun				= ini.ReadString	("Patterns.SettingsScreen",	"pSettingsRun",				"");
	pSettingsPageSwitch			= ini.ReadString	("Patterns.SettingsScreen",	"pSettingsPageSwitch",			"");
	pFooterBuild				= ini.ReadString	("Patterns.SettingsScreen",	"pFooterBuild",				"");
	pPromptText					= ini.ReadString	("Patterns.SettingsScreen",	"pPromptText",				"");
	pPauseCollectEntries		= ini.ReadString	("Patterns.SettingsScreen",	"pPauseCollectEntries",		"");
	pPausePanelPageSetup		= ini.ReadString	("Patterns.SettingsScreen",	"pPausePanelPageSetup",		"");
	pGrowPauseEntries			= ini.ReadString	("Patterns.SettingsScreen",	"pGrowPauseEntries",			"");
	pPanelHolder				= ini.ReadString	("Patterns.SettingsScreen",	"pPanelHolder",				"");
	pPauseGetTab				= ini.ReadString	("Patterns.SettingsScreen",	"pPauseGetTab",				"");
	pTransientPackageCall		= ini.ReadString	("Patterns.SettingsScreen",	"pTransientPackageCall",	"");
	pPauseSelectedIndex			= ini.ReadString	("Patterns.SettingsScreen",	"pPauseSelectedIndex",		"");
	pPauseClose					= ini.ReadString	("Patterns.SettingsScreen",	"pPauseClose",				"");
	pPauseSettingsEnabled		= ini.ReadString	("Patterns.SettingsScreen",	"pPauseSettingsEnabled",	"");
	pPauseSettingsKeepScreen	= ini.ReadString	("Patterns.SettingsScreen",	"pPauseSettingsKeepScreen",	"");
	// Paks
	pPakMount					= ini.ReadString	("Patterns.Paks",		"pPakMount",				"");
	pConfigInit					= ini.ReadString	("Patterns.Paks",		"pConfigInit",				"");
	pConfigGlobals				= ini.ReadString	("Patterns.Paks",		"pConfigGlobals",			"");
	pConfigSetString			= ini.ReadString	("Patterns.Paks",		"pConfigSetString",			"");
	pConfigGetString			= ini.ReadString	("Patterns.Paks",		"pConfigGetString",			"");
	pConfigFindFile				= ini.ReadString	("Patterns.Paks",		"pConfigFindFile",			"");
	pConfigFileDirty			= ini.ReadString	("Patterns.Paks",		"pConfigFileDirty",			"");
	pLoadFileToString			= ini.ReadString	("Patterns.Paks",		"pLoadFileToString",		"");
	// Engine
	pStaticFindObject			= ini.ReadString	("Patterns.Engine",		"pStaticFindObject",		"");
	pStaticLoadObject			= ini.ReadString	("Patterns.Engine",		"pStaticLoadObject",		"");
	pStaticConstructObject		= ini.ReadString	("Patterns.Engine",		"pStaticConstructObject",	"");
	pObjectArray				= ini.ReadString	("Patterns.Engine",		"pObjectArray",				"");
}
