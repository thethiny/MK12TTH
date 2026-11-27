#pragma once
#include "..\IniReader.h"
#include <string>
#include <vector>
#include <unordered_map>

namespace Log {
	enum Level : int {
		None = 0,
		Info = 1,
		Verbose = 2,
		Debug = 5, // Manually added
		Flood = 10, // Debug but they spit out everything
		Drown = 100 // Debug but they spit out everything everytime. Use with caution.
	};
}

class eSettingsManager {
public:
	void Init();

	inline bool ShouldLog(int level) { return (bDebug && level <= Log::Debug) || iLogLevel >= level; }

	inline bool ShouldFlood(bool toggle) { return iLogLevel >= Log::Drown || (iLogLevel >= Log::Flood && toggle); }

	inline bool ShouldLogFloyd() { return bFloydDebug || ShouldLog(Log::Verbose); }

	inline bool ShouldLogProfile() { return bProfileDebug || ShouldLog(Log::Verbose); }

	inline bool ShouldLogDev() { return bDevLogs; }

public:
	// Settings

	bool bEnableKeyboardHotkeys;

	// Debug
	bool bEnableConsoleWindow;
	bool bPauseOnStart;
	int	iLogLevel;
	bool bDebug;
	bool bAllowNonMK;
	bool bFloydDebug;
	bool bProfileDebug;
	bool bDevLogs;
	struct {
		bool bFName = false;
		bool bEndpoint = false;
		bool bCurl = false;
	} Floods;

	// Toggles
	std::string szFloydTowerMode;
	std::string szAttractModeDelay;
	bool bFloydTowerFromGame;

	// Addresses

	// Patterns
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
	// Version
	std::string pNRSClientVersion;
	std::string pBuildVersion;
	std::string pBuildDate;
	std::string pChangelist;
	//Floyd
	std::string pSecretFightCondPat;
	std::string pGetChallengesFromHash;
	std::string pGetFloydHashInputString;
	std::string pGetFloydHashInputString2;
	std::string pGetTacoHashInputString;
	std::string pGetTacoSchedule;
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
	std::string pMessageBoxCallback;
	// Game State
	std::string pMainLoop;
	std::string pFrameTick;
	std::string pOnlineModeCheck;
	std::string pModeManagerGetter;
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
	std::string pTransientPackageCall; // these require a full restart on fail, can't rollback a transient call
	std::string pPauseSelectedIndex;
	std::string pPauseClose;
	// Paks
	std::string pPakMount;
	std::string pConfigInit;
	std::string pConfigGlobals;
	std::string pConfigSetString;
	std::string pConfigGetString;
	std::string pConfigFindFile;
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
	std::string pGetStatsContainer;
	std::string pGetProfileStat;
	std::string pGetProfileStatBits;
	std::string pFloydSeed;
	std::string pFloydLevel;
	std::string pFloydLevelSession;
	std::string pFloydRetries;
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
	std::string pTowersSetup;
	std::string pGetFloydVictories;
	// Engine
	std::string pStaticFindObject;
	std::string pStaticLoadObject;
	std::string pStaticConstructObject;
	std::string pObjectArray;

	// Menu Section
	std::string hkCheats;
	std::string hkMenu;
	std::string hkInfo;
	int iVKCheats;
	int iVKMenuToggle;
	int iVKMenuInfo;

	//Other
	int iLogSize;
	bool FORCE_CHECK_VER = false;
	std::string szGameVer;
	std::string szModLoader;
	std::string szAntiCheatEngine;
	std::string szCurlSetOpt;
	std::string szCurlPerform;

	//Private Server
	std::string szServerUrl;
};

class eFirstRunManager {
public:
	void Init();
	void Save();

public:
	bool bPaidModWarned;

private:
	CIniReader* ini;
};

class eCachedPatternsManager {
private:
	static const size_t MAX_BUILDS = 5;
	struct CacheBuild {
		uint64_t								hash;
		std::vector<std::string>				keys;
		std::vector<uint64_t>					offsets;
		std::unordered_map<std::string, size_t>	index;
	};

	std::string szPath;
	std::vector<CacheBuild> builds;
	bool bEnabled = false;
	bool isDirty = false;
	bool isWriteQueued = false;
	bool bAutoFlush = true;
	SRWLOCK lock = SRWLOCK_INIT;
	static __int64 gameAddr;

	static uint64_t* Find(CacheBuild& in, const std::string& key);
	static void Put(CacheBuild& in, const std::string& key, uint64_t offset);
	void Load(uint64_t hash);
	bool LoadBinary(const std::string& bytes);
	void LoadIni(const std::string& text, uint64_t hash);
	void Write();
	void QueueWrite();

public:
	void Init(uint64_t hash, const char* name = "PatternsCache");
	void Flush();
	void WriteQueued();

	static std::string Key(const std::string& pattern);
	void Set(const std::string& pattern, uint64_t value);
	uint64_t Get(const std::string& pattern);
	bool Has(const std::string& pattern);

	void EnableAutoFlush() { bAutoFlush = true; }
	void DisableAutoFlush() { bAutoFlush = false; }

	~eCachedPatternsManager() { Flush(); }
};

extern eSettingsManager* SettingsMgr;
extern eFirstRunManager* FirstRunMgr;
extern eCachedPatternsManager* CachedPatternsMgr;