#include "eSettingsManager.h"

#include "StateFile.h"
#include <Windows.h>

eSettingsManager*		SettingsMgr			= new eSettingsManager();
eFirstRunManager*		FirstRunMgr			= new eFirstRunManager;
eCachedPatternsManager*	CachedPatternsMgr	= new eCachedPatternsManager;
__int64 eCachedPatternsManager::gameAddr = (__int64)GetModuleHandle(nullptr);

// Patterns and settings were getting too clutterred. TODO: Rename this section and group it properly
namespace NewPatterns {
	constexpr const char* FindScript				= "69 C9 93 01 00 01 33 C8 48 83 EA 01 75 ? E8 ? ? ? ? 4C 8B F0 48 85 C0";
	constexpr const char* FightStartupCall			= "48 8B F9 E8 ? ? ? ? BA 01 00 00 00 B9 20 01 00 00 E8 ? ? ? ? 33 DB 48 85 C0 74";
	constexpr const char* FightStartupCallCpu		= "48 85 C9 74 05 E8 ? ? ? ? 48 8B CE E8 ? ? ? ? 48 8B 5C";
	constexpr const char* TransientPackageCall		= "E8 ? ? ? ? 4C 8B 44 24 78 48 8B C8 48 89 5C 24 38 45 33 C9 48 89 5C 24 30 48 8B D7 88 5C 24 28";
	// TODO: The below patterns contain stack stuff that do not survive updates
	constexpr const char* StaticFindObject			= "48 89 5C 24 08 48 89 74 24 18 55 57 41 54 41 56 41 57 48 8B EC 48 83 EC 60 80 3D ? ? ? ? 00 45 0F B6 F1 49 8B F8 48 8B DA 4C 8B F9"; // Needs a different pattern
	constexpr const char* StaticLoadObject			= "4C 89 4C 24 20 48 89 54 24 10 48 89 4C 24 08 55 53 56 57 41 54 41 55 41 56 41 57 48 8B EC 48 83 EC 68 45 33 F6"; // Needs a different pattern
	constexpr const char* StaticConstructObject		= "48 89 5C 24 10 48 89 74 24 18 55 57 41 54 41 56 41 57 48 8D AC 24 50 FF FF FF 48 81 EC B0 01 00 00 48 8B 05 ? ? ? ? 48 33 C4 48 89 85 A8 00 00 00 48 8B 39 4C 8D 25 ? ? ? ? 4C 8B 79 08 48 8B D9 8B 71 18 4C 8B 71 28 F7 87 CC 00 00 00 80 00 00 10"; // Needs a different pattern
	constexpr const char* ObjectArray				= "0F BA EB 19 83 E0 FB 89 47 08 45 33 C0 48 8D 0D ? ? ? ? 48 8B D7 E8";
}

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

static const char		CACHE_MAGIC[4]		= { 'T', 'P', 'C', 'F' };
static const uint32_t	CACHE_VERSION		= 1;
static const DWORD		WRITE_DELAY_MS		= 1000; // Avoid corrupted files, and allows for stagger

void PutBytes(std::string& out, const void* value, size_t size)
{
	out.append((const char*)value, size);
}

bool TakeBytes(const std::string& in, size_t& at, void* value, size_t size)
{
	if (at + size > in.size())
		return false;

	memcpy(value, in.data() + at, size);
	at += size;
	return true;
}

DWORD WINAPI PatternCacheWriter(LPVOID self)
{
	Sleep(WRITE_DELAY_MS);
	((eCachedPatternsManager*)self)->WriteQueued();
	return 0;
}

uint64_t* eCachedPatternsManager::Find(CacheBuild& in, const std::string& key)
{
	if (!in.index.count(key))
		return nullptr;

	return &in.offsets[in.index[key]];
}

void eCachedPatternsManager::Put(CacheBuild& in, const std::string& key, uint64_t offset)
{
	uint64_t* stored = Find(in, key);
	if (stored)
	{
		*stored = offset;
		return;
	}

	in.index[key] = in.keys.size();
	in.keys.push_back(key);
	in.offsets.push_back(offset);
}

void eCachedPatternsManager::Init(uint64_t hash, const char* name)
{
	char modulePath[MAX_PATH * 4] = {};
	GetModuleFileNameA((HINSTANCE)&__ImageBase, modulePath, sizeof(modulePath));
	std::string folder = modulePath;
	folder = folder.substr(0, folder.find_last_of("/\\") + 1);

	AcquireSRWLockExclusive(&lock);
	szPath = folder + name + ".cache";
	builds.clear();
	Load(hash);
	bEnabled = hash != 0;
	if (bEnabled)
	{
		size_t running = builds.size();

		for (size_t i = 0; i < builds.size(); i++)
		{
			if (builds[i].hash == hash)
				running = i;
		}

		if (running == builds.size())
		{
			CacheBuild added;
			added.hash = hash;
			builds.insert(builds.begin(), added);
			isDirty = true;
		}
		else if (running != 0)
		{
			CacheBuild moved = builds[running];
			builds.erase(builds.begin() + running);
			builds.insert(builds.begin(), moved);
			isDirty = true;
		}

		if (builds.size() > MAX_BUILDS)
		{
			builds.resize((size_t)MAX_BUILDS);
			isDirty = true;
		}

		if (isDirty)
			QueueWrite();
	}

	ReleaseSRWLockExclusive(&lock);
}

void eCachedPatternsManager::Load(uint64_t hash)
{
	HANDLE file = CreateFileA(szPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return;

	std::string bytes;
	LARGE_INTEGER size = {};

	if (GetFileSizeEx(file, &size) && size.QuadPart > 0 && size.QuadPart < (1ll << 30))
	{
		bytes.resize((size_t)size.QuadPart);
		DWORD read = 0;
		if (!ReadFile(file, &bytes[0], (DWORD)bytes.size(), &read, nullptr))
			read = 0;

		bytes.resize(read);
	}

	CloseHandle(file);

	if (bytes.size() >= sizeof(CACHE_MAGIC) && memcmp(bytes.data(), CACHE_MAGIC, sizeof(CACHE_MAGIC)) == 0)
	{
		if (!LoadBinary(bytes))
		{
			builds.clear();
			isDirty = true;
		}
	}
	else
	{
		LoadIni(bytes, hash);
		isDirty = !builds.empty();
	}
}

bool eCachedPatternsManager::LoadBinary(const std::string& bytes)
{
	size_t at = sizeof(CACHE_MAGIC);

	uint32_t version = 0, buildCount = 0;
	if (!TakeBytes(bytes, at, &version, sizeof(version)) || version != CACHE_VERSION || !TakeBytes(bytes, at, &buildCount, sizeof(buildCount)))
		return false;

	for (uint32_t i = 0; i < buildCount; i++)
	{
		CacheBuild cacheBuild;
		uint32_t count = 0;

		if (!TakeBytes(bytes, at, &cacheBuild.hash, sizeof(cacheBuild.hash)) || !TakeBytes(bytes, at, &count, sizeof(count)))
			return false;

		for (uint32_t j = 0; j < count; j++)
		{
			uint32_t keyLength = 0;
			uint64_t offset = 0;

			if (!TakeBytes(bytes, at, &keyLength, sizeof(keyLength)) || at + keyLength > bytes.size())
				return false;

			std::string key = bytes.substr(at, keyLength);
			at += keyLength;
			if (!TakeBytes(bytes, at, &offset, sizeof(offset)))
				return false;

			Put(cacheBuild, key, offset);
		}

		builds.push_back(cacheBuild);
	}

	return true;
}

void eCachedPatternsManager::LoadIni(const std::string& text, uint64_t hash)
{
	int current = -1;
	size_t at = 0;

	while (at < text.size())
	{
		size_t end = text.find('\n', at);
		if (end == std::string::npos)
			end = text.size();

		std::string line = text.substr(at, end - at);
		at = end + 1;

		while (!line.empty() && (line[line.size() - 1] == '\r' || line[line.size() - 1] == ' ' || line[line.size() - 1] == '\t'))
			line.erase(line.size() - 1);

		if (line.empty() || line[0] == ';')
			continue;

		if (line[0] == '[')
		{
			size_t close = line.find(']');
			std::string name = line.substr(1);
			if (close != std::string::npos)
				name = line.substr(1, close - 1);

			uint64_t sectionHash = strtoull(name.c_str(), nullptr, 16);
			size_t dot = name.find('.');
			if (dot == 8) // Backwards compatibility
			{
				if (hash && (sectionHash << 32) == (hash & 0xFFFFFFFF00000000ull))
					sectionHash = hash;
				else
					sectionHash = 0;
			}

			current = -1;

			for (size_t i = 0; i < builds.size(); i++)
			{
				if (builds[i].hash == sectionHash)
					current = (int)i;
			}

			if (current == -1 && sectionHash)
			{
				CacheBuild added;
				added.hash = sectionHash;
				builds.push_back(added);
				current = (int)builds.size() - 1;
			}

			continue;
		}

		size_t equals = line.rfind('=');
		if (current == -1 || equals == std::string::npos)
			continue;

		uint64_t offset = strtoull(line.c_str() + equals + 1, nullptr, 16);

		std::string key = Key(line.substr(0, equals));
		if (offset && !Find(builds[current], key))
			Put(builds[current], key, offset);
	}
}

void eCachedPatternsManager::Write()
{
	std::string Out(CACHE_MAGIC, sizeof(CACHE_MAGIC));
	PutBytes(Out, &CACHE_VERSION, sizeof(CACHE_VERSION));

	uint32_t buildCount = (uint32_t)builds.size();
	PutBytes(Out, &buildCount, sizeof(buildCount));

	for (size_t i = 0; i < builds.size(); i++)
	{
		const CacheBuild& cacheBuild = builds[i];
		uint32_t count = (uint32_t)cacheBuild.keys.size();
		PutBytes(Out, &cacheBuild.hash, sizeof(cacheBuild.hash));
		PutBytes(Out, &count, sizeof(count));

		for (size_t j = 0; j < cacheBuild.keys.size(); j++)
		{
			uint32_t keyLength = (uint32_t)cacheBuild.keys[j].size();
			PutBytes(Out, &keyLength, sizeof(keyLength));
			Out += cacheBuild.keys[j];
			PutBytes(Out, &cacheBuild.offsets[j], sizeof(cacheBuild.offsets[j]));
		}
	}

	std::string temp = szPath + ".tmp";
	HANDLE file = CreateFileA(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return;

	DWORD written = 0;
	bool isOk = WriteFile(file, Out.data(), (DWORD)Out.size(), &written, nullptr) && written == Out.size();
	CloseHandle(file);
	if (isOk && MoveFileExA(temp.c_str(), szPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		isDirty = false;
	else
		DeleteFileA(temp.c_str());
}

void eCachedPatternsManager::QueueWrite()
{
	if (isWriteQueued || !bAutoFlush)
		return;

	isWriteQueued = true;

	HANDLE writer = CreateThread(nullptr, 0, PatternCacheWriter, this, 0, nullptr);
	if (writer)
		CloseHandle(writer);
	else
		isWriteQueued = false;
}

void eCachedPatternsManager::WriteQueued()
{
	AcquireSRWLockExclusive(&lock);
	isWriteQueued = false;

	if (isDirty)
		Write();

	ReleaseSRWLockExclusive(&lock);
}

void eCachedPatternsManager::Flush()
{
	AcquireSRWLockExclusive(&lock);

	if (isDirty && !szPath.empty())
		Write();

	ReleaseSRWLockExclusive(&lock);
}

std::string eCachedPatternsManager::Key(const std::string& pattern)
{
	std::string result;
	size_t i = 0;

	while (i < pattern.size())
	{
		while (i < pattern.size() && isspace((unsigned char)pattern[i]))
			i++;

		size_t start = i;

		while (i < pattern.size() && !isspace((unsigned char)pattern[i]))
			i++;

		if (start == i)
			break;

		std::string token = pattern.substr(start, i - start);
		if (token.find('?') != std::string::npos)
			token = "?";

		for (size_t j = 0; j < token.size(); j++)
			token[j] = (char)toupper((unsigned char)token[j]);

		if (!result.empty())
			result += " ";

		result += token;
	}

	return result;
}

void eCachedPatternsManager::Set(const std::string& pattern, uint64_t value)
{
	AcquireSRWLockExclusive(&lock);

	if (bEnabled)
	{
		uint64_t offset = value;
		if (value > (uint64_t)gameAddr)
			offset = value - gameAddr;

		std::string key = Key(pattern);
		uint64_t* stored = Find(builds[0], key);
		if (!stored || *stored != offset)
		{
			Put(builds[0], key, offset);
			isDirty = true;
			QueueWrite();
		}
	}

	ReleaseSRWLockExclusive(&lock);
}

uint64_t eCachedPatternsManager::Get(const std::string& pattern)
{
	uint64_t result = 0;
	AcquireSRWLockExclusive(&lock);

	if (bEnabled)
	{
		uint64_t* stored = Find(builds[0], Key(pattern));
		if (stored && *stored)
			result = *stored + gameAddr;
	}

	ReleaseSRWLockExclusive(&lock);
	return result;
}

bool eCachedPatternsManager::Has(const std::string& pattern)
{
	return Get(pattern) != 0;
}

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

void eSettingsManager::Init()
{
	CIniReader ini("");

	// Debug Settings
	bEnableConsoleWindow		= ini.ReadBoolean	("Settings.Debug",		"bEnableConsoleWindow",		false);
	bPauseOnStart				= ini.ReadBoolean	("Settings.Debug",		"bPauseOnStart",			false);
	bDebug						= ini.ReadBoolean	("Settings.Debug",		"bDebug",					false);
	bAllowNonMK					= ini.ReadBoolean	("Settings.Debug",		"bAllowNonMK",				false);
	bFloydDebug					= ini.ReadBoolean	("Settings.Debug",		"bFloydDebug",				false);
	bProfileDebug				= ini.ReadBoolean	("Settings.Debug",		"bProfileDebug",			false);
	bDevLogs					= ini.ReadBoolean	("Settings.Debug",		"bDevLogs",					false);

	// Flood Toggles
	Floods.bFName				= ini.ReadBoolean	("Settings.Debug.FloodToggles",	"bFName",			false);
	Floods.bEndpoint			= ini.ReadBoolean	("Settings.Debug.FloodToggles",	"bEndpoint",		false);
	Floods.bCurl				= ini.ReadBoolean	("Settings.Debug.FloodToggles",	"bCurl",			false);

	// Settings
	iLogSize					= ini.ReadInteger	("Settings",			"iLogSize",					50);
	iLogLevel					= ini.ReadInteger	("Settings",			"iLogLevel",				Log::None);
	szGameVer					= ini.ReadString	("Settings",			"szGameVer",				"0.103");
	szModLoader					= ini.ReadString	("Settings",			"szModLoader",				"Kernel32.CreateFileW");
	szAntiCheatEngine			= ini.ReadString	("Settings",			"szAntiCheatEngine",		"User32.EnumChildWindows");
	szCurlSetOpt				= ini.ReadString	("Settings",			"szCurlSetOpt",				"libcurl.curl_easy_setopt");
	szCurlPerform				= ini.ReadString	("Settings",			"szCurlPerform",			"libcurl.curl_easy_perform");
	bEnableKeyboardHotkeys		= ini.ReadBoolean	("Settings",			"bEnableKeyboardHotkeys",	true);
	// Patches
	szFloydTowerMode			= ini.ReadString	("Patches",				"szFloydTowerMode",			"Game");
	bFloydTowerFromGame			= _stricmp(szFloydTowerMode.c_str(), "Calculated") != 0;
	szAttractModeDelay			= ini.ReadString	("Patches",				"szAttractModeDelay",		"Game");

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
	// Version
	pNRSClientVersion			= ini.ReadString	("Patterns.Version",	"pNRSClientVersion",		"");
	pBuildVersion				= ini.ReadString	("Patterns.Version",	"pBuildVersion",			"");
	pBuildDate					= ini.ReadString	("Patterns.Version",	"pBuildDate",				"");
	pChangelist					= ini.ReadString	("Patterns.Version",	"pChangelist",				"");
	// Floyd
	pSecretFightCondPat			= ini.ReadString	("Patterns.Floyd",		"pSecretFightCondPat",		"");
	pGetChallengesFromHash		= ini.ReadString	("Patterns.Floyd",		"pGetChallengesFromHash",	"");
	pGetFloydHashInputString	= ini.ReadString	("Patterns.Floyd",		"pGetFloydHashInputString",	"");
	pGetFloydHashInputString2	= ini.ReadString	("Patterns.Floyd",		"pGetFloydHashInputString2", "");
	pGetTacoHashInputString		= ini.ReadString	("Patterns.Floyd",		"pGetTacoHashInputString",	"");
	pGetTacoSchedule			= ini.ReadString	("Patterns.Floyd",		"pGetTacoSchedule",			"");
	pTowersSetup				= ini.ReadString	("Patterns.Floyd",		"pTowersSetup",				"");
	pGetFloydVictories			= ini.ReadString	("Patterns.Floyd",		"pGetFloydVictories",		"");
	pAttractModeIdle			= ini.ReadString	("Patterns.MainMenu",	"pAttractModeIdle",			"");
	pAttractModeLimit			= ini.ReadString	("Patterns.MainMenu",	"pAttractModeLimit",			"");
	pFindScript					= ini.ReadString	("Patterns.MainMenu",	"pFindScript",				NewPatterns::FindScript);
	pKeepRunning				= ini.ReadString	("Patterns.MainMenu",	"pKeepRunning",				"");
	pFocusLost					= ini.ReadString	("Patterns.MainMenu",	"pFocusLost",				"");
	pFocusLostPause				= ini.ReadString	("Patterns.MainMenu",	"pFocusLostPause",			"");
	pBootWaitFirst				= ini.ReadString	("Patterns.MainMenu",	"pBootWaitFirst",			"");
	pBootWaitSecond				= ini.ReadString	("Patterns.MainMenu",	"pBootWaitSecond",			"");
	pBootWaitThird				= ini.ReadString	("Patterns.MainMenu",	"pBootWaitThird",			"");
	pBootStudioLogos			= ini.ReadString	("Patterns.MainMenu",	"pBootStudioLogos",			"");
	pBootMovieSkip				= ini.ReadString	("Patterns.MainMenu",	"pBootMovieSkip",			"");
	pGetStatsContainer			= ini.ReadString	("Patterns.Floyd",		"pGetStatsContainer",		"");
	pGetProfileStat				= ini.ReadString	("Patterns.Floyd",		"pGetProfileStat",			"");
	pGetProfileStatBits			= ini.ReadString	("Patterns.Floyd",		"pGetProfileStatBits",		"");
	pFloydSeed					= ini.ReadString	("Patterns.Floyd",		"pFloydSeed",				"");
	pFloydLevel					= ini.ReadString	("Patterns.Floyd",		"pFloydLevel",				"");
	pFloydLevelSession			= ini.ReadString	("Patterns.Floyd",		"pFloydLevelSession",		"");
	pFloydRetries				= ini.ReadString	("Patterns.Floyd",		"pFloydRetries",			"");
	pAnnouncerReroll			= ini.ReadString	("Patterns.Announcer",	"pAnnouncerReroll",			"");
	pAnnouncerMenuApply			= ini.ReadString	("Patterns.Announcer",	"pAnnouncerMenuApply",		"");
	pApplyAnnouncer				= ini.ReadString	("Patterns.Announcer",	"pApplyAnnouncer",			"");
	pEngineNameConstruct		= ini.ReadString	("Patterns.Announcer",	"pEngineNameConstruct",		"");
	pGetCurrentMission			= ini.ReadString	("Patterns.Announcer",	"pGetCurrentMission",		"");
	pGetTeam					= ini.ReadString	("Patterns.Announcer",	"pGetTeam",					"");
	pGetTeamDefinitions			= ini.ReadString	("Patterns.Announcer",	"pGetTeamDefinitions",		"");
	pFightStartupCall			= ini.ReadString	("Patterns.Announcer",	"pFightStartupCall",		NewPatterns::FightStartupCall);
	pFightStartupCallCpu		= ini.ReadString	("Patterns.Announcer",	"pFightStartupCallCpu",		NewPatterns::FightStartupCallCpu);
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
	pMessageBoxCallback			= ini.ReadString	("Patterns.MessageBox",	"pMessageBoxCallback",		"");
	// Game State
	pMainLoop					= ini.ReadString	("Patterns.GameState",	"pMainLoop",				"");
	pFrameTick					= ini.ReadString	("Patterns.GameState",	"pFrameTick",				"");
	pOnlineModeCheck			= ini.ReadString	("Patterns.GameState",	"pOnlineModeCheck",			"");
	pModeManagerGetter			= ini.ReadString	("Patterns.GameState",	"pModeManagerGetter",		"");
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
	pTransientPackageCall		= ini.ReadString	("Patterns.SettingsScreen",	"pTransientPackageCall",	NewPatterns::TransientPackageCall);
	pPauseSelectedIndex			= ini.ReadString	("Patterns.SettingsScreen",	"pPauseSelectedIndex",		"");
	pPauseClose					= ini.ReadString	("Patterns.SettingsScreen",	"pPauseClose",				"");
	// Paks
	pPakMount					= ini.ReadString	("Patterns.Paks",		"pPakMount",				"");
	pConfigInit					= ini.ReadString	("Patterns.Paks",		"pConfigInit",				"");
	pConfigGlobals				= ini.ReadString	("Patterns.Paks",		"pConfigGlobals",			"");
	pConfigSetString			= ini.ReadString	("Patterns.Paks",		"pConfigSetString",			"");
	pConfigGetString			= ini.ReadString	("Patterns.Paks",		"pConfigGetString",			"");
	pConfigFindFile				= ini.ReadString	("Patterns.Paks",		"pConfigFindFile",			"");
	pLoadFileToString			= ini.ReadString	("Patterns.Paks",		"pLoadFileToString",		"");
	// Engine
	pStaticFindObject			= ini.ReadString	("Patterns.Engine",		"pStaticFindObject",		NewPatterns::StaticFindObject);
	pStaticLoadObject			= ini.ReadString	("Patterns.Engine",		"pStaticLoadObject",		NewPatterns::StaticLoadObject);
	pStaticConstructObject		= ini.ReadString	("Patterns.Engine",		"pStaticConstructObject",	NewPatterns::StaticConstructObject);
	pObjectArray				= ini.ReadString	("Patterns.Engine",		"pObjectArray",				NewPatterns::ObjectArray);

	// Keybinds
	hkMenu						= ini.ReadString	("Keybinds",			"hkMenu",					"F1");
	hkInfo						= ini.ReadString	("Keybinds",			"hkInfo",					"TAB");
	hkCheats					= ini.ReadString	("Keybinds",			"hkCheats",					"F12");

	// Private Server
	szServerUrl					= ini.ReadString	("Server",				"szServerUrl",				"");
}
