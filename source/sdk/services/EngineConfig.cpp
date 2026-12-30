#include "sdk/game/mkutils.h"
#include "EngineConfig.h"

#include "sdk/core/Events.h"
#include "sdk/core/HookInfo.h"
#include "sdk/core/IniReader.h"
#include "sdk/core/StateFile.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"
#include "PakMods.h"
#include <Windows.h>
#include <map>
#include <fstream>
#include <algorithm>

namespace EngineConfig {
	constexpr const wchar_t*	LOOSE_NAME			= L"engine.ini";
	static uint32_t				configFileDirty		= 0; // 0x50

	typedef void				(__fastcall SetStringType)	(void* config, const wchar_t* section, const wchar_t* key, const wchar_t* value, void* fileName);
	typedef MK12UE::FString*	(__fastcall GetStringType)	(void* config, MK12UE::FString* out, const wchar_t* section, const wchar_t* key, void* fileName);
	typedef char*				(__fastcall FindFileType)	(void* config, void* fileName, bool isCreate);
	typedef bool				(__fastcall LoadFileType)	(MK12UE::FString* out, const wchar_t* fileName, uint8_t verifyFlags, uint32_t readFlags);

	static std::vector<LooseFile>	Loose;
	static GameFunctions			Game = {};

	std::wstring Lower(std::wstring text)
	{
		for (size_t i = 0; i < text.size(); i++)
			text[i] = (wchar_t)towlower(text[i]);

		return text;
	}

	std::wstring Trim(const std::wstring& text)
	{
		size_t start = text.find_first_not_of(L" \t\r\n");

		size_t end = text.find_last_not_of(L" \t\r\n");

		if (start == std::wstring::npos)
			return L"";

		return text.substr(start, end - start + 1);
	}

	std::vector<EngineIniValue> Parse(const std::wstring& text)
	{
		std::vector<EngineIniValue> values;
		std::map<std::wstring, int> seen;
		std::wstring section;

		for (size_t start = 0; start < text.size();)
		{
			size_t end = text.find(L'\n', start);
			if (end == std::wstring::npos)
				end = text.size();

			std::wstring line = Trim(text.substr(start, end - start));
			start = end + 1;
			if (line.empty() || line[0] == L';' || line[0] == L'#')
				continue;

			if (line[0] == L'[' && line[line.size() - 1] == L']')
			{
				section = line.substr(1, line.size() - 2);
				continue;
			}

			size_t equals = line.find(L'=');
			if (section.empty() || equals == std::wstring::npos || wcschr(L"+-.!", line[0]))
				continue;

			EngineIniValue iniValue = {};
			iniValue.szSection = section;
			iniValue.szKey = Trim(line.substr(0, equals));
			iniValue.szText = Trim(line.substr(equals + 1));
			if (seen[Lower(section) + L"\n" + Lower(iniValue.szKey)]++ == 0)
				values.push_back(iniValue);
		}

		std::vector<EngineIniValue> single;

		for (size_t i = 0; i < values.size(); i++)
		{
			if (seen[Lower(values[i].szSection) + L"\n" + Lower(values[i].szKey)] == 1)
				single.push_back(values[i]);
		}

		return single;
	}

	std::wstring ReadText(const std::wstring& path)
	{
		std::string bytes;

		std::ifstream File(path.c_str(), std::ios::binary);
		if (File)
		{
			File.seekg(0, std::ios::end);
			bytes.resize((size_t)File.tellg());
			File.seekg(0, std::ios::beg);

			if (!bytes.empty())
				File.read(&bytes[0], bytes.size());
		}

		if (bytes.size() >= 2 && (uint8_t)bytes[0] == 0xFF && (uint8_t)bytes[1] == 0xFE)
			return std::wstring((const wchar_t*)(bytes.data() + 2), (bytes.size() - 2) / sizeof(wchar_t));

		size_t skip = 0;
		if (bytes.size() >= 3 && (uint8_t)bytes[0] == 0xEF && (uint8_t)bytes[1] == 0xBB && (uint8_t)bytes[2] == 0xBF)
			skip = 3;

		int size = MultiByteToWideChar(CP_UTF8, 0, bytes.data() + skip, (int)(bytes.size() - skip), nullptr, 0);
		std::wstring text(size, L'\0');
		if (size > 0)
			MultiByteToWideChar(CP_UTF8, 0, bytes.data() + skip, (int)(bytes.size() - skip), &text[0], size);

		return text;
	}

	const PakMods::PakMod* OwnerOf(const std::wstring& modFolder)
	{
		const std::vector<PakMods::PakMod>& mods = PakMods::List();

		for (size_t i = 0; i < mods.size(); i++)
		{
			const PakMods::PakMod& pakMod = mods[i];
			if (pakMod.from == PakMods::Source::ModsFolder && !pakMod.szFolder.empty() && !_wcsicmp(pakMod.szFolder.c_str(), modFolder.c_str()))
				return &pakMod;
		}

		return nullptr;
	}

	// The plugins' folders have mods too, so a file knows its mod by key, not by its folder in Content\Mods
	const PakMods::PakMod* OwnerOf(const LooseFile& file)
	{
		return PakMods::Find(file.szModKey);
	}

	struct FoundIni {
		std::wstring szPath;
		std::wstring szFolder;
	};

	void FindInis(const std::wstring& dir, const std::wstring& folder, std::vector<FoundIni>& found, bool& stop)
	{
		WIN32_FIND_DATAW data;
		HANDLE find = FindFirstFileW(PakMods::PathAppend(dir, L"*").c_str(), &data);
		if (find == INVALID_HANDLE_VALUE)
		{
			stop = true;
			return;
		}

		do
		{
			std::wstring name = data.cFileName;
			if (name == L"." || name == L"..")
				continue;

			std::wstring path = PakMods::PathAppend(dir, name);

			if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				std::wstring sub = name;
				if (!folder.empty())
					sub = folder + L"/" + name;

				if (!(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) || data.dwReserved0 != IO_REPARSE_TAG_SYMLINK)
					FindInis(path, sub, found, stop);

				if (stop)
					break;

				continue;
			}

			if (Lower(name) != LOOSE_NAME)
				continue;

			FoundIni ini = {};
			ini.szPath = path;
			ini.szFolder = folder;
			found.push_back(ini);
		} while (FindNextFileW(find, &data));

		FindClose(find);
	}

	std::vector<FoundIni> FindInis(const std::wstring& root)
	{
		std::vector<FoundIni> found;
		bool stop = false;

		FindInis(root, L"", found, stop);
		return found;
	}

	void WarnOutside(PakMods::Source from)
	{
		std::vector<FoundIni> found = FindInis(PakMods::Root(from));

		for (size_t i = 0; i < found.size(); i++)
		{
			if (from == PakMods::Source::Paks || found[i].szFolder.empty())
				printfWarning("Engine Config: %ls isn't used, put it in its mod's folder in Content\\Mods", found[i].szPath.c_str());
		}
	}

	void Scan()
	{
		Loose.clear();
		/*std::vector<FoundIni> found = FindInis(PakMods::Root(PakMods::Source::ModsFolder));

		for (size_t i = 0; i < found.size(); i++)
		{
			const std::wstring& relative = found[i].szFolder;
			std::wstring modFolder = relative.substr(0, relative.find(L'/'));
			if (relative.empty() || !OwnerOf(modFolder))
				continue;

			LooseFile file;
			file.szModFolder = modFolder;
			file.szPath = found[i].szPath;
			file.values = Parse(ReadText(file.szPath));
			printfInfo("Engine Config: %ls has %zu values", file.szPath.c_str(), file.values.size());
			Loose.push_back(file);
		}*/
		const std::vector<PakMods::PakMod>& mods = PakMods::List();

		for (size_t i = 0; i < mods.size(); i++)
		{
			const PakMods::PakMod& pakMod = mods[i];
			if (pakMod.from == PakMods::Source::Paks || pakMod.szFolder.empty())
				continue;

			std::vector<FoundIni> found = FindInis(PakMods::PathAppend(pakMod.szRoot, pakMod.szFolder));

			for (size_t j = 0; j < found.size(); j++)
			{
				LooseFile file;
				file.szModFolder = pakMod.szFolder;
				file.szModKey = pakMod.szKey;
				file.szPath = found[j].szPath;
				file.values = Parse(ReadText(file.szPath));
				printfInfo("Engine Config: %ls has %zu values", file.szPath.c_str(), file.values.size());
				Loose.push_back(file);
			}
		}

		WarnOutside(PakMods::Source::ModsFolder);
		WarnOutside(PakMods::Source::Paks);
	}

	std::vector<const LooseFile*> FilesFor(const PakMods::PakMod& pakMod)
	{
		std::vector<const LooseFile*> files;

		for (size_t i = 0; i < Loose.size(); i++)
		{
			// if (pakMod.from == PakMods::Source::ModsFolder && !pakMod.szFolder.empty() && !_wcsicmp(Loose[i].szModFolder.c_str(), pakMod.szFolder.c_str()))
			if (Loose[i].szModKey == pakMod.szKey)
				files.push_back(&Loose[i]);
		}

		return files;
	}

	void SetGameFunctions(const GameFunctions& functions)
	{
		Game = functions;
	}

	bool IsLooseFileOn(const LooseFile& file)
	{
		const PakMods::PakMod* owner = OwnerOf(file);
		return owner && owner->bEnabled;
	}

	std::wstring CurrentValue(void* config, const EngineIniValue& iniValue)
	{
		MK12UE::FString current = { nullptr, 0, 0 };
		((GetStringType*)Game.lpGetString)(config, &current, iniValue.szSection.c_str(), iniValue.szKey.c_str(), Game.lpEngineIniName);
		if (!current.Data)
			return L"";

		std::wstring text = current.Data;

		if (MK12::MemoryFree)
			MK12::MemoryFree(current.Data);

		return text;
	}

	int Apply(void* config, const std::vector<EngineIniValue>& values, const std::wstring& from, std::map<std::wstring, std::wstring>& setBy)
	{
		int applied = 0;

		for (size_t i = 0; i < values.size(); i++)
		{
			const EngineIniValue& iniValue = values[i];
			std::wstring id = Lower(iniValue.szSection + L"|" + iniValue.szKey);

			if (setBy.count(id))
				printfWarning("Engine Config: %ls sets [%ls] %ls again, after %ls", from.c_str(), iniValue.szSection.c_str(), iniValue.szKey.c_str(), setBy[id].c_str());
			else if (CurrentValue(config, iniValue) == iniValue.szText)
				continue;

			((SetStringType*)Game.lpSetString)(config, iniValue.szSection.c_str(), iniValue.szKey.c_str(), iniValue.szText.c_str(), Game.lpEngineIniName);
			setBy[id] = from;
			applied++;
			printfInfo("Engine Config: [%ls] %ls=%ls (%ls)", iniValue.szSection.c_str(), iniValue.szKey.c_str(), iniValue.szText.c_str(), from.c_str());
		}

		return applied;
	}

	bool WeakerFirst(const LooseFile* a, const LooseFile* b)
	{
		return OwnerOf(*a)->mountRank > OwnerOf(*b)->mountRank;
	}

	void Inject()
	{
		if (!Game.lpConfig || !*Game.lpConfig || !Game.lpEngineIniName || !Game.lpSetString || !Game.lpGetString)
			return;

		void* config = *Game.lpConfig;

		char* file = nullptr;
		if (Game.lpFindFile)
			file = ((FindFileType*)Game.lpFindFile)(config, Game.lpEngineIniName, false);

		bool dirty = file && file[configFileDirty];

		std::map<std::wstring, std::wstring> setBy;
		int applied = 0;
		std::vector<const LooseFile*> inOrder;

		for (size_t i = 0; i < Loose.size(); i++)
		{
			if (IsLooseFileOn(Loose[i]))
				inOrder.push_back(&Loose[i]);
		}

		std::stable_sort(inOrder.begin(), inOrder.end(), WeakerFirst);

		for (size_t i = 0; i < inOrder.size(); i++)
			applied += Apply(config, inOrder[i]->values, OwnerOf(*inOrder[i])->szRootName + L"\\" + inOrder[i]->szModFolder, setBy);

		if (MK12::LoadFileToString)
		{
			const std::vector<PakMods::PakMod>& mods = PakMods::List();

			for (size_t i = 0; i < mods.size(); i++)
			{
				const PakMods::PakMod& pakMod = mods[i];
				if (!pakMod.bEnabled)
					continue;

				MK12UE::FString text = { nullptr, 0, 0 };

				std::wstring path = std::wstring(HookInfo.szModConfigInPak) + pakMod.szName + L".ini";
				if (MK12::LoadFileToString(&text, path.c_str(), 0, 0) && text.Data)
					applied += Apply(config, Parse(text.Data), pakMod.szName, setBy);

				if (text.Data && MK12::MemoryFree)
					MK12::MemoryFree(text.Data);
			}
		}

		char clean = 0;
		if (file && !dirty)
			GamePatcher->WriteTransient(file + configFileDirty, &clean, sizeof(clean), "EngineConfigDirty");

		if (applied)
			printfSuccess("Engine Config: %d values from mods", applied);
	}

	void __fastcall ConfigInitProxy()
	{
		MK12::InitializeConfigSystem();
		Events::Notify(Events::Id::ConfigLoaded);
	}

	void EngineConfigInject(void*)
	{
		Inject();
	}

	bool Ready()
	{
		Scan();
		return true;
	}

	bool Hook()
	{
		printf("\n==EngineConfigHooks==\n");
		// Scan(); // In Ready, after the mod list is
		uint64_t globals = GamePatcher->ResolvePattern(PatternsMgr->pConfigGlobals, "ConfigGlobals");

		GameFunctions functions = {};

		if (globals)
		{
			functions.lpConfig = (void**)ProcessPatch::ResolveDestination(globals, 3, 7, 4);
			functions.lpEngineIniName = (void*)ProcessPatch::ResolveDestination(globals + 0x24, 3, 7, 4);
		}

		functions.lpSetString = (void*)GamePatcher->ResolvePattern(PatternsMgr->pConfigSetString, "ConfigSetString");
		functions.lpGetString = (void*)GamePatcher->ResolvePattern(PatternsMgr->pConfigGetString, "ConfigGetString");
		functions.lpFindFile = (void*)GamePatcher->ResolvePattern(PatternsMgr->pConfigFindFile, "ConfigFindFile");
		MK12::LoadFileToString = (MK12::LoadFileToStringType*)GamePatcher->ResolvePattern(PatternsMgr->pLoadFileToString, "LoadFileToString");

		uint64_t patAddr = GamePatcher->ResolvePattern(PatternsMgr->pConfigFileDirty, "ConfigFileDirty");
		if (patAddr)
			configFileDirty = (uint32_t)ProcessPatch::GetMemberOffset(patAddr + 3); // mov byte ptr [r14+50h], 1 // 0x50

		if (!functions.lpConfig || !functions.lpEngineIniName || !functions.lpSetString || !functions.lpGetString || !configFileDirty
		   || !GamePatcher->ProxyByPattern(PatternsMgr->pConfigInit, "ConfigInit", 9,
				ConfigInitProxy, &MK12::InitializeConfigSystem, PATCH_CALL)
		)
		{
			printfError("Engine Config not working!");
			return false;
		}

		SetGameFunctions(functions);
		Events::AddHandler(Events::Id::ConfigLoaded, (void*)EngineConfigInject, nullptr, Events::Priority::Default);

		if (!MK12::LoadFileToString)
			printfWarning("Pak file reader not found, only loose Engine.ini files are read");

		printfSuccess("Engine Config On");
		return true;
	}
}
