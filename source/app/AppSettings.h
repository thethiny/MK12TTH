#pragma once
#include "sdk/core/IniReader.h"
#include <string>

class eAppSettingsManager {
public:
	void Init();

public:
	// Settings
	bool bEnableKeyboardHotkeys;

	// Toggles
	std::string szFloydTowerMode;
	bool bFloydTowerFromGame;

	// Patterns
	std::string pSecretFightCondPat;
	std::string pGetChallengesFromHash;
	std::string pGetFloydHashInputString;
	std::string pGetFloydHashInputString2;
	std::string pGetTacoHashInputString;
	std::string pGetTacoSchedule;
	std::string pGetStatsContainer;
	std::string pGetProfileStat;
	std::string pGetProfileStatBits;
	std::string pFloydSeed;
	std::string pFloydLevel;
	std::string pFloydLevelSession;
	std::string pFloydRetries;
	std::string pTowersSetup;
	std::string pGetFloydVictories;
	std::string pMapModeGetProfile;
	std::string pStatSet;

	// Menu Section
	std::string hkCheats;
	std::string hkMenu;
	std::string hkInfo;
	int iVKCheats;
	int iVKMenuToggle;
	int iVKMenuInfo;

	//Other
	bool FORCE_CHECK_VER = false;
	std::string szGameVer;
	std::string szModLoader;
	std::string szAntiCheatEngine;
	std::string szCurlSetOpt;
	std::string szCurlPerform;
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

extern eAppSettingsManager* AppSettingsMgr;
extern eFirstRunManager* FirstRunMgr;
