#pragma once
#include "sdk/core/IniReader.h"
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
	std::string szAttractModeDelay;

	//Other
	int iLogSize;

	//Private Server
	std::string szServerUrl;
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
extern eCachedPatternsManager* CachedPatternsMgr;