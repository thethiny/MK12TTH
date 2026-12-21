#include "eSettingsManager.h"

#include "sdk/core/ModFiles.h"
#include "sdk/core/StateFile.h"
#include <Windows.h>

eSettingsManager*		SettingsMgr			= new eSettingsManager();
eCachedPatternsManager*	CachedPatternsMgr	= new eCachedPatternsManager;
__int64 eCachedPatternsManager::gameAddr = (__int64)GetModuleHandle(nullptr);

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

void eCachedPatternsManager::Init(uint64_t hash)
{
	char modulePath[MAX_PATH * 4] = {};
	GetModuleFileNameA((HINSTANCE)&__ImageBase, modulePath, sizeof(modulePath));
	std::string folder = modulePath;
	folder = folder.substr(0, folder.find_last_of("/\\") + 1);

	AcquireSRWLockExclusive(&lock);
	szPath = folder + ModFiles::Cache();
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
	// Patches
	szAttractModeDelay			= ini.ReadString	("Patches",				"szAttractModeDelay",		"Game");

	// Private Server
	szServerUrl					= ini.ReadString	("Server",				"szServerUrl",				"");
}
