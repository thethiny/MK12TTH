#pragma once
#include <string>

class eGamePatternsManager {
public:
	void Init();

public:
	std::string pPakTocCheck;
	std::string pUNameObjGetPat;
	std::string pFPathLoadPat;
	std::string pFPath2LoadPat;
	std::string pFPathCLoadPat;
	std::string pEndpointLoader;
	std::string pProfileGetter;
	std::string pOnlineSubsystem;
	std::string pOnlineCheck;
	std::string pAuthToken;
	// Curl
	std::string pCurlSetOpt;
	std::string pCurlMultiAddHandle;
	std::string pCurlMultiInfoRead;
	// Build
	std::string pPlatformSteam;
	std::string pPlatformEpic;
	std::string pPlatformXbox;
	std::string pPakKeyFirst;
	std::string pPakKeySecond;
	std::string pPakKeyThird;
	// Version
	std::string pNRSClientVersion;
	std::string pBuildVersion;
	std::string pBuildDate;
	std::string pChangelist;
	// Message Box
	std::string pTextFromString;
	std::string pFindText;
	std::string pMessageBoxConstruct;
	std::string pMessageBoxSetTitle;
	std::string pMessageBoxAddButton;
	std::string pMessageBoxShow;
	std::string pMessageBoxClose;
	std::string pMessageBoxDestruct;
	std::string pPlayerInputPressed;
	std::string pPlayerInputUpdate;
	std::string pToastDriverCall;
	std::string pToastEnqueue;
	std::string pRealloc;
	std::string pLocalPlayerInfo;
	std::string pLocalPlayerPlayer;
	std::string pMessageBoxCallback;
	// Game State
	std::string pMainLoop;
	std::string pFrameTick;
	std::string pOnlineModeCheck;
	std::string pModeManagerGetter;
	std::string pGamePhaseSetter;
	// Settings Screen
	std::string pSettingsBuildTabs;
	std::string pSettingsCopyTabs;
	std::string pMenuEntryConstruct;
	std::string pSettingsTabConstruct;
	std::string pSettingsTabDestruct;
	std::string pGrowArray;
	std::string pStringReserve;
	std::string pFindTextPlatform;
	std::string pMemoryFree;
	std::string pMainMenuCopyTabs;
	std::string pSettingsVersionText;
	std::string pSettingsRun;
	std::string pSettingsPageSwitch;
	std::string pFooterBuild;
	std::string pPromptText;
	std::string pPauseCollectEntries;
	std::string pPausePanelPageSetup;
	std::string pGrowPauseEntries;
	std::string pPanelHolder;
	std::string pPauseGetTab;
	std::string pTransientPackageCall; // these require a full restart on fail, can't rollback a transient call
	std::string pPauseSelectedIndex;
	std::string pPauseClose;
	std::string pPauseSettingsEnabled;
	std::string pPauseSettingsKeepScreen;
	// Paks
	std::string pPakMount;
	std::string pConfigInit;
	std::string pConfigGlobals;
	std::string pConfigSetString;
	std::string pConfigGetString;
	std::string pConfigFindFile;
	std::string pConfigFileDirty;
	std::string pLoadFileToString;
	std::string pAttractModeIdle;
	std::string pAttractModeLimit;
	std::string pFindScript;
	std::string pKeepRunning;
	std::string pFocusLost;
	std::string pFocusLostPause;
	std::string pBootWaitFirst;
	std::string pBootWaitSecond;
	std::string pBootWaitThird;
	std::string pAnnouncerReroll;
	std::string pAnnouncerMenuApply;
	std::string pApplyAnnouncer;
	std::string pEngineNameConstruct;
	std::string pGetCurrentMission;
	std::string pGetTeam;
	std::string pGetTeamDefinitions;
	std::string pFightStartupCall;
	std::string pFightStartupCallCpu;
	std::string pBootStudioLogos;
	std::string pBootMovieSkip;
	// Engine
	std::string pStaticFindObject;
	std::string pStaticLoadObject;
	std::string pStaticConstructObject;
	std::string pObjectArray;
};

extern eGamePatternsManager* PatternsMgr;
