#include "sdk/game/mkutils.h"
#include "PakMods.h"

#include "sdk/core/Events.h"
#include "sdk/core/HookInfo.h"
#include "sdk/core/IniReader.h"
#include "sdk/core/StateFile.h"
#include "sdk/game/mk12.h"
#include "sdk/game/PakContents.h"
#include "sdk/patch/GamePatchManager.h"
#include "utils/TextUtils.h"
#include <Windows.h>
#include <map>
#include <set>
#include <cwctype>
#include <fstream>
#include <algorithm>
#include <unordered_map>

namespace PakMods {
	constexpr const wchar_t*	PAKS_MARKER				= L"/content/paks/";
	constexpr const wchar_t*	DESCRIPTION_FILE		= L"description.txt";
	constexpr size_t			DESCRIPTION_MAX_BYTES	= 4096;
	constexpr size_t			DESCRIPTION_MAX_CHARS	= 1500;
	constexpr const wchar_t*	GAME_ROOT				= L"../../../";			// Relative to the exe, leads to the pak folder's location
	constexpr uint32_t			CONTENT_PAK_ORDER		= 3;					// Pakchunk Default Priority
	constexpr uint32_t			MODS_ORDER				= CONTENT_PAK_ORDER + 1; // _P<n>: + 1 + n

	static std::vector<PakMod>			Mods;
	static std::vector<std::wstring>	DisabledKeys; // Paks, lowercase
	static std::wstring					paksRoot;
	static std::wstring					modsRoot;
	static bool							modsMounted = false;
	static bool							scanned = false;

	struct ExtraFolder {
		std::wstring	szPath;
		std::wstring	szName;
	};
	static std::vector<ExtraFolder>		ExtraFolders;

	std::wstring Lower(std::wstring text)
	{
		for (size_t i = 0; i < text.size(); i++)
			text[i] = (wchar_t)towlower(text[i]);

		return text;
	}

	std::wstring ForwardSlashes(std::wstring text)
	{
		for (size_t i = 0; i < text.size(); i++)
		{
			if (text[i] == L'\\')
				text[i] = L'/';
		}

		return text;
	}

	std::wstring Join(const std::wstring& folder, const std::wstring& name)
	{
		if (folder.empty())
			return name;

		return folder + L"/" + name;
	}

	bool StartsWith(const std::wstring& text, const wchar_t* prefix)
	{
		return text.rfind(prefix, 0) == 0;
	}

	bool EndsWith(const std::wstring& text, const wchar_t* suffix)
	{
		size_t length = wcslen(suffix);
		return text.size() >= length && text.compare(text.size() - length, length, suffix) == 0;
	}

	std::wstring PathAppend(const std::wstring& path, const std::wstring& part)
	{
		std::wstring out = path;
		if (!out.empty() && out[out.size() - 1] != L'\\' && out[out.size() - 1] != L'/')
			out += L'\\';

		return out + part;
	}

	bool IsGamePak(const std::wstring& name, const std::wstring& folder)
	{
		// pakchunkN/pakpcN-WindowsNoEditor, global
		if (!folder.empty())
			return false;

		std::wstring lowered = Lower(name);
		return lowered == L"global" || ((StartsWith(lowered, L"pakchunk") || StartsWith(lowered, L"pakpc")) && EndsWith(lowered, L"-windowsnoeditor"));
	}

	int PriorityFromName(const std::wstring& name)
	{
		// "Name_P12" -> 12, a plain "_P" is UE's patch naming
		size_t at = Lower(name).rfind(L"_p");
		if (at == std::wstring::npos || at + 2 >= name.size() || name.size() - at - 2 > 6)
			return -1;

		for (size_t i = at + 2; i < name.size(); i++)
		{
			if (!iswdigit(name[i]))
				return -1;
		}

		return _wtoi(name.c_str() + at + 2);
	}

	// The game's sort key. MK1 mods are weird and order isn't consistent.
	std::wstring MountKey(const PakMod& pakMod, const PakContainer& pak)
	{
		return Lower(Join(Join(pakMod.szFolder, pak.szFolder), pak.szName) + L".pak");
	}

	std::wstring MountKey(const PakMod& pakMod)
	{
		if (pakMod.paks.empty())
			return Lower(Join(pakMod.szFolder, pakMod.szName));

		return MountKey(pakMod, pakMod.paks.front());
	}

	uint32_t TopOrder(const PakMod& pakMod)
	{
		uint32_t top = 0;

		for (size_t i = 0; i < pakMod.paks.size(); i++)
			top = (std::max)(top, pakMod.paks[i].order);

		return top;
	}

	bool ComparePaks(const PakContainer& a, const PakContainer& b)
	{
		return Lower(Join(a.szFolder, a.szName)) < Lower(Join(b.szFolder, b.szName));
	}

	void OrderModsFolder()
	{
		for (size_t i = 0; i < Mods.size(); i++)
		{
			PakMod& pakMod = Mods[i];
			if (pakMod.from == Source::Paks)
				continue;

			std::sort(pakMod.paks.begin(), pakMod.paks.end(), ComparePaks);

			uint32_t order = MODS_ORDER;
			if (pakMod.priority >= 0)
				order = MODS_ORDER + 1 + (uint32_t)pakMod.priority;

			for (size_t j = 0; j < pakMod.paks.size(); j++)
				pakMod.paks[j].order = order;
		}
	}

	bool StrongerMount(const PakMod* a, const PakMod* b)
	{
		bool oursA = a->type == Kind::IoStoreOnly;
		bool oursB = b->type == Kind::IoStoreOnly;

		if (TopOrder(*a) != TopOrder(*b))
			return TopOrder(*a) > TopOrder(*b);
		else if (a->from == Source::Paks && oursA != oursB)
			return oursA;
		else
			return MountKey(*a) > MountKey(*b);
	}

	// Sort by <n> from above
	void RankMounts()
	{
		std::vector<PakMod*> order;

		for (size_t i = 0; i < Mods.size(); i++)
			order.push_back(&Mods[i]);

		std::stable_sort(order.begin(), order.end(), StrongerMount);

		for (size_t i = 0; i < order.size(); i++)
			order[i]->mountRank = (int)i;
	}

	bool IsGameAsset(const std::wstring& file)
	{
		return EndsWith(file, L".uasset") || EndsWith(file, L".umap") || EndsWith(file, L".uexp") || EndsWith(file, L".ubulk");
	}

	// mod description closest to the root
	std::wstring DescriptionIn(const PakContents::PakListing& listing)
	{
		std::wstring found;

		std::wstring name = std::wstring(L"/") + DESCRIPTION_FILE;

		for (size_t i = 0; i < listing.files.size(); i++)
		{
			const std::wstring& file = listing.files[i];
			bool isMatch = file == DESCRIPTION_FILE || (file.size() > name.size() && file.compare(file.size() - name.size(), name.size(), name) == 0);
			if (isMatch && (found.empty() || file.size() < found.size()))
				found = file;
		}

		if (found.empty())
			return L"";

		return GAME_ROOT + found;
	}

	struct FileSet {
		std::vector<std::wstring>				list;
		std::unordered_map<std::wstring, bool>	has;

		void Add(const std::vector<std::wstring>& files)
		{
			for (size_t i = 0; i < files.size(); i++)
			{
				if (!has.count(files[i]))
				{
					has[files[i]] = true;
					list.push_back(files[i]);
				}
			}
		}
	};

	struct ModContents {
		FileSet pak;
		FileSet ioStore;
	};

	size_t CountShared(const FileSet& mine, const FileSet& theirs, bool otherWins, std::unordered_map<std::wstring, bool>& lost)
	{
		size_t shared = 0;

		for (size_t i = 0; i < mine.list.size(); i++)
		{
			if (!theirs.has.count(mine.list[i]))
				continue;

			shared++;

			if (otherWins)
				lost[mine.list[i]] = true;
		}

		return shared;
	}

	bool StrongerOverride(const PakOverride& a, const PakOverride& b)
	{
		return Find(a.szKey)->mountRank < Find(b.szKey)->mountRank;
	}

	// Assume all mods are on during check
	void AnalyzeLoading(const std::wstring& lastGamePak)
	{
		std::vector<ModContents> All(Mods.size()), Loading(Mods.size());

		for (size_t i = 0; i < Mods.size(); i++)
		{
			PakMod* pakMod = &Mods[i];

			bool isRead = true;

			for (size_t j = 0; j < pakMod->paks.size(); j++)
			{
				PakContainer& pak = pakMod->paks[j];
				if (pak.type != Kind::IoStoreOnly)
				{
					PakContents::PakListing files = PakContents::ReadPak(FileOf(*pakMod, pak, L".pak"));
					isRead &= files.isRead;
					All[i].pak.Add(files.files);
					pak.szDescriptionInPak = DescriptionIn(files);
					if (pak.loads)
						Loading[i].pak.Add(files.files);
				}

				if (pak.type != Kind::Pak)
				{
					PakContents::PakListing files = PakContents::ReadUtoc(FileOf(*pakMod, pak, L".utoc"));
					isRead &= files.isRead;
					All[i].ioStore.Add(files.files);

					if (pak.loads)
						Loading[i].ioStore.Add(files.files);
				}
			}

			pakMod->load.contentsRead = isRead;
			pakMod->load.files = All[i].pak.list.size() + All[i].ioStore.list.size();

			bool hasAssets = false;

			for (size_t j = 0; j < All[i].pak.list.size() && !hasAssets; j++)
				hasAssets = IsGameAsset(All[i].pak.list[j]);

			pakMod->load.assetsInPakOnly = pakMod->type == Kind::Pak && hasAssets;
			pakMod->load.afterGameFiles = pakMod->from == Source::Paks && pakMod->type != Kind::IoStoreOnly && !lastGamePak.empty() && MountKey(*pakMod) < lastGamePak;
			pakMod->load.szLastGamePak = lastGamePak;
		}

		for (size_t i = 0; i < Mods.size(); i++)
		{
			PakMod& pakMod = Mods[i];

			std::unordered_map<std::wstring, bool> lost;

			for (size_t j = 0; j < Mods.size(); j++)
			{
				const PakMod& other = Mods[j];
				if (j == i || !AnyLoads(other))
					continue;

				bool otherWins = other.mountRank < pakMod.mountRank;
				size_t shared = CountShared(All[i].pak, Loading[j].pak, otherWins, lost);
				shared += CountShared(All[i].ioStore, Loading[j].ioStore, otherWins, lost);
				if (!shared)
					continue;

				PakOverride with = {};
				with.szKey = other.szKey;
				with.files = shared;
				if (otherWins)
					pakMod.load.lostTo.push_back(with);
				else
					pakMod.load.winsOver.push_back(with);
			}

			pakMod.load.lost = lost.size();
			std::sort(pakMod.load.lostTo.begin(), pakMod.load.lostTo.end(), StrongerOverride);
			if (pakMod.load.lost)
				printfWarning("Mods: %s gets %zu of its %zu files from other mods", pakMod.szKey.c_str(), pakMod.load.lost, pakMod.load.files);
		}
	}

	std::wstring ParentFolder(const std::wstring& path)
	{
		size_t slash = path.find_last_of(L"\\/");
		if (slash == std::wstring::npos)
			return L"";

		return path.substr(0, slash);
	}

	std::wstring ContentFolder()
	{
		// MK12\Binaries\Win64\MK12.exe
		wchar_t exePath[MAX_PATH] = {};
		GetModuleFileNameW(nullptr, exePath, MAX_PATH);
		return PathAppend(ParentFolder(ParentFolder(ParentFolder(exePath))), L"Content");
	}

	struct FoundPak {
		std::wstring	szModFolder;
		std::wstring	szModName;
		std::wstring	szPakFolder;	// Under the mod
		std::wstring	szPakName;
		bool			hasPak;
		bool			hasIoStore;
	};

	struct ScanState {
		std::wstring					szRoot;
		Source							from;
		std::wstring*					szLastGamePak;
		std::vector<FoundPak>			found;
		std::map<std::wstring, size_t>	index;
		bool							stopRequested;	// Like the game's directory iterator
	};

	void AddFound(ScanState& scan, const std::wstring& folder, const std::wstring& name, const std::wstring& extension)
	{
		if (scan.from == Source::Paks && IsGamePak(name, folder))
		{
			std::wstring key = Lower(name) + extension;
			if (scan.szLastGamePak && extension == L".pak" && StartsWith(key, L"pakchunk") && key > *scan.szLastGamePak)
				*scan.szLastGamePak = key;

			return;
		}

		FoundPak pak = {};
		pak.szModFolder = folder;
		pak.szModName = name;
		pak.szPakName = name; // A pak of its own

		if (scan.from != Source::Paks && !folder.empty())
		{
			size_t slash = folder.find(L'/');
			std::wstring top = folder.substr(0, slash);
			pak.szModFolder = top;
			pak.szModName = top;
			if (slash != std::wstring::npos)
				pak.szPakFolder = folder.substr(slash + 1);
		}

		std::wstring key = pak.szModFolder + L"\n" + pak.szModName + L"\n" + pak.szPakFolder + L"\n" + pak.szPakName;
		if (!scan.index.count(key))
		{
			scan.index[key] = scan.found.size();
			scan.found.push_back(pak);
		}

		FoundPak& entry = scan.found[scan.index[key]];

		if (extension == L".pak")
			entry.hasPak = true;
		else
			entry.hasIoStore = true;
	}

	void ScanFolder(ScanState& scan, const std::wstring& folder)
	{
		if (scan.stopRequested)
			return;

		std::wstring dir = scan.szRoot;
		if (!folder.empty())
			dir = PathAppend(scan.szRoot, folder);

		WIN32_FIND_DATAW data;
		HANDLE find = FindFirstFileW(PathAppend(dir, L"*").c_str(), &data);
		if (find == INVALID_HANDLE_VALUE)
		{
			scan.stopRequested = true;
			return;
		}

		do
		{
			std::wstring name = data.cFileName;
			if (name == L"." || name == L"..")
				continue;

			if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				// Directory symlinks aren't followed, only junctions
				if (!(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) || data.dwReserved0 != IO_REPARSE_TAG_SYMLINK)
					ScanFolder(scan, Join(folder, name));

				if (scan.stopRequested)
					break;

				continue;
			}

			size_t dot = name.rfind(L'.');
			if (dot == std::wstring::npos || dot == 0)
				continue;

			std::wstring extension = Lower(name.substr(dot));
			if (extension == L".pak" || extension == L".utoc")
				AddFound(scan, folder, name.substr(0, dot), extension);
		} while (FindNextFileW(find, &data));

		FindClose(find);
	}

	bool CompareFound(const FoundPak& a, const FoundPak& b)
	{
		if (a.szModFolder != b.szModFolder)
			return a.szModFolder < b.szModFolder;

		if (a.szModName != b.szModName)
			return a.szModName < b.szModName;

		if (a.szPakFolder != b.szPakFolder)
			return a.szPakFolder < b.szPakFolder;

		return a.szPakName < b.szPakName;
	}

	// Paks: one mod per pak. Mods: one per top folder
	std::vector<FoundPak> Scan(const std::wstring& root, Source from, std::wstring* lastGamePak)
	{
		ScanState state;
		state.szRoot = root;
		state.from = from;
		state.szLastGamePak = lastGamePak;
		state.stopRequested = false;
		ScanFolder(state, L"");
		std::sort(state.found.begin(), state.found.end(), CompareFound);
		return state.found;
	}

	void AddMods(const std::vector<FoundPak>& found, Source from, CIniReader& stateIni, const std::wstring& root, const std::wstring& rootName, const std::wstring& keyPrefix)
	{
		for (size_t first = 0; first < found.size();)
		{
			PakMod pakMod;
			pakMod.from = from;
			pakMod.szRoot = root;
			pakMod.szRootName = rootName;
			pakMod.szFolder = found[first].szModFolder;
			pakMod.szName = found[first].szModName;

			bool allPak = true;

			size_t next = first;

			for (; next < found.size() && found[next].szModFolder == pakMod.szFolder && found[next].szModName == pakMod.szName; next++)
			{
				PakContainer pak;
				pak.szFolder = found[next].szPakFolder;
				pak.szName = found[next].szPakName;
				pak.type = Kind::IoStoreOnly;
				if (!found[next].hasIoStore)
					pak.type = Kind::Pak;
				else if (found[next].hasPak)
					pak.type = Kind::IoStore;

				pak.order = CONTENT_PAK_ORDER;
				allPak &= pak.type == Kind::Pak;
				pakMod.paks.push_back(pak);
			}

			first = next;
			pakMod.type = Kind::IoStore;
			if (allPak)
				pakMod.type = Kind::Pak;
			else if (pakMod.paks.size() == 1)
				pakMod.type = pakMod.paks.front().type;

			std::wstring path = pakMod.szFolder;
			if (from == Source::Paks)
				path = Join(pakMod.szFolder, pakMod.szName);
			else if (pakMod.szFolder.empty())
				path = pakMod.szName;

			if (from != Source::Paks)
			{
				pakMod.szKey = Narrow(keyPrefix + path);
				pakMod.priority = PriorityFromName(pakMod.szName);
			}
			else
				pakMod.szKey = Narrow(path);

			pakMod.bEnabled = stateIni.ReadBoolean((char*)StateFile::MODS, (char*)pakMod.szKey.c_str(), true);
			if (!pakMod.bEnabled && from == Source::Paks)
				DisabledKeys.push_back(Lower(path));

			Mods.push_back(pakMod);
		}
	}

	std::wstring Trimmed(std::wstring text)
	{
		std::wstring noReturns;
		for (size_t i = 0; i < text.size(); i++)
		{
			if (text[i] != L'\r')
				noReturns += text[i];
		}

		size_t first = noReturns.find_first_not_of(L" \t\n");
		if (first == std::wstring::npos)
			return L"";

		noReturns = noReturns.substr(first, noReturns.find_last_not_of(L" \t\n") - first + 1);
		if (noReturns.size() > DESCRIPTION_MAX_CHARS)
			return noReturns.substr(0, DESCRIPTION_MAX_CHARS) + L"...";

		return noReturns;
	}

	std::wstring ReadDescription(const std::wstring& path)
	{
		// UTF-8 or UTF-16 only
		std::ifstream File(path.c_str(), std::ios::binary);
		if (!File)
			return L"";

		std::string bytes(DESCRIPTION_MAX_BYTES, '\0');
		File.read(&bytes[0], bytes.size());
		bytes.resize((size_t)File.gcount());

		std::wstring text;

		if (bytes.size() >= 2 && (uint8_t)bytes[0] == 0xFF && (uint8_t)bytes[1] == 0xFE)
			text.assign((const wchar_t*)(bytes.data() + 2), (bytes.size() - 2) / sizeof(wchar_t));
		else
		{
			size_t skip = 0;
			if (bytes.rfind("\xEF\xBB\xBF", 0) == 0)
				skip = 3;

			int size = MultiByteToWideChar(CP_UTF8, 0, bytes.data() + skip, (int)(bytes.size() - skip), nullptr, 0);
			text.resize(size);
			if (size > 0)
				MultiByteToWideChar(CP_UTF8, 0, bytes.data() + skip, (int)(bytes.size() - skip), &text[0], size);
		}

		return Trimmed(text);
	}

	std::wstring TreeOrder(const std::wstring& path)
	{
		// Subfolders right after their folder
		std::wstring key = Lower(path);
		for (size_t i = 0; i < key.size(); i++)
		{
			if (key[i] == L'/')
				key[i] = L'\x01';
		}

		return key;
	}

	std::vector<std::wstring> FolderChain(const std::wstring& folder)
	{
		// "a/b/c" -> "a", "a/b", "a/b/c"
		std::vector<std::wstring> chain;

		for (size_t slash = 0; !folder.empty(); slash++)
		{
			slash = folder.find(L'/', slash);
			chain.push_back(folder.substr(0, slash));
			if (slash == std::wstring::npos)
				break;
		}

		return chain;
	}

	bool IsInside(const std::wstring& path, const std::wstring& folder)
	{
		std::wstring lowered = Lower(path);
		std::wstring parent = Lower(folder);
		return lowered.size() > parent.size() && lowered.compare(0, parent.size(), parent) == 0 && lowered[parent.size()] == L'/';
	}

	static const PakMod* sortingMod = nullptr; // For ComparePakIndex

	bool ComparePakIndex(size_t A, size_t B)
	{
		const PakContainer& pakA = sortingMod->paks[A];
		const PakContainer& pakB = sortingMod->paks[B];
		if (Lower(pakA.szFolder) != Lower(pakB.szFolder))
			return TreeOrder(pakA.szFolder) < TreeOrder(pakB.szFolder);

		return Lower(pakA.szName) < Lower(pakB.szName);
	}

	void BuildSwitches(PakMod& pakMod, CIniReader& stateIni)
	{
		for (size_t i = 0; i < pakMod.paks.size(); i++)
			pakMod.paks[i].loads = pakMod.bEnabled;

		/*if (pakMod.from == Source::ModsFolder && !pakMod.szFolder.empty())
			pakMod.szDescription = ReadDescription(PathAppend(PathAppend(modsRoot, pakMod.szFolder), DESCRIPTION_FILE));

		if (pakMod.from != Source::ModsFolder || pakMod.paks.size() < 2)
			return;*/
		if (pakMod.from != Source::Paks && !pakMod.szFolder.empty())
			pakMod.szDescription = ReadDescription(PathAppend(PathAppend(pakMod.szRoot, pakMod.szFolder), DESCRIPTION_FILE));

		if (pakMod.from == Source::Paks || pakMod.paks.size() < 2)
			return;

		std::map<std::wstring, size_t> paksUnder; // Folder -> paks under it

		for (size_t i = 0; i < pakMod.paks.size(); i++)
		{
			std::vector<std::wstring> chain = FolderChain(pakMod.paks[i].szFolder);

			for (size_t j = 0; j < chain.size(); j++)
				paksUnder[Lower(chain[j])]++;
		}

		std::vector<size_t> Sorted(pakMod.paks.size());

		for (size_t i = 0; i < Sorted.size(); i++)
			Sorted[i] = i;

		sortingMod = &pakMod;
		std::sort(Sorted.begin(), Sorted.end(), ComparePakIndex);
		sortingMod = nullptr;

		std::set<std::wstring> added;

		for (size_t i = 0; i < Sorted.size(); i++)
		{
			size_t index = Sorted[i];
			const PakContainer* pak = &pakMod.paks[index];

			int depth = 1;

			std::vector<std::wstring> chain = FolderChain(pak->szFolder);

			for (size_t j = 0; j < chain.size(); j++)
			{
				const std::wstring& folder = chain[j];
				if (paksUnder[Lower(folder)] < 2)
					continue;

				if (added.insert(Lower(folder)).second)
				{
					PakSwitch folderSwitch;
					folderSwitch.szPath = folder;
					folderSwitch.szName = folder;
					size_t slash = folder.rfind(L'/');
					if (slash != std::wstring::npos)
						folderSwitch.szName = folder.substr(slash + 1);

					folderSwitch.isFolder = true;
					folderSwitch.depth = depth;
					folderSwitch.szDescription = ReadDescription(PathAppend(PathAppend(PathAppend(pakMod.szRoot, pakMod.szFolder), folder), DESCRIPTION_FILE));
					pakMod.switches.push_back(folderSwitch);
				}

				depth++;
			}

			PakSwitch pakSwitch;
			pakSwitch.szPath = Join(pak->szFolder, pak->szName);
			pakSwitch.szName = pak->szName;
			pakSwitch.depth = depth;
			pakSwitch.pak = index;
			pakMod.switches.push_back(pakSwitch);
		}

		for (size_t i = 0; i < pakMod.switches.size(); i++)
		{
			PakSwitch* entry = &pakMod.switches[i];
			entry->szKey = pakMod.szKey + "/" + Narrow(entry->szPath);
			entry->bEnabled = stateIni.ReadBoolean((char*)StateFile::MODS, (char*)entry->szKey.c_str(), true);
		}

		for (size_t i = 0; i < pakMod.switches.size(); i++)
		{
			const PakSwitch& entry = pakMod.switches[i];
			if (entry.isFolder)
				continue;

			PakContainer& pak = pakMod.paks[entry.pak];
			pak.loads = pakMod.bEnabled && entry.bEnabled;

			for (size_t j = 0; j < pakMod.switches.size(); j++)
			{
				const PakSwitch& folderSwitch = pakMod.switches[j];
				if (folderSwitch.isFolder && !folderSwitch.bEnabled && IsInside(entry.szPath, folderSwitch.szPath))
					pak.loads = false;
			}
		}
	}

	bool AnyLoads(const PakMod& pakMod)
	{
		for (size_t i = 0; i < pakMod.paks.size(); i++)
		{
			if (pakMod.paks[i].loads)
				return true;
		}

		return false;
	}

	// Content\Mods, then the plugins' folders, then Content\Paks
	int SourceRank(Source from)
	{
		if (from == Source::ModsFolder)
			return 0;

		if (from == Source::ExtraFolder)
			return 1;

		return 2;
	}

	bool CompareMods(const PakMod& a, const PakMod& b)
	{
		if (a.from != b.from)
			return SourceRank(a.from) < SourceRank(b.from);

		return Lower(Join(a.szFolder, a.szName)) < Lower(Join(b.szFolder, b.szName));
	}

	void Init()
	{
		Mods.clear();
		DisabledKeys.clear();
		std::wstring content = ContentFolder();
		paksRoot = PathAppend(content, L"Paks");
		modsRoot = PathAppend(content, HookInfo.szModRoot);

		std::wstring lastGamePak; // This is for pak mods that we deprioritize, used as fallback
		CIniReader StateIni((char*)StateFile::FileName());
		AddMods(Scan(modsRoot, Source::ModsFolder, nullptr), Source::ModsFolder, StateIni, modsRoot, L"Content\\" + std::wstring(HookInfo.szModRoot), HookInfo.szModStateKeyPrefix);
		AddMods(Scan(paksRoot, Source::Paks, &lastGamePak), Source::Paks, StateIni, paksRoot, L"Content\\Paks", L"");

		for (size_t i = 0; i < ExtraFolders.size(); i++)
		{
			std::wstring keyPrefix = ForwardSlashes(ExtraFolders[i].szName) + L"/";
			AddMods(Scan(ExtraFolders[i].szPath, Source::ExtraFolder, nullptr), Source::ExtraFolder, StateIni, ExtraFolders[i].szPath, ExtraFolders[i].szName, keyPrefix);
		}

		std::sort(Mods.begin(), Mods.end(), CompareMods);
		OrderModsFolder();
		size_t off = 0, inModsFolder = 0;

		for (size_t i = 0; i < Mods.size(); i++)
		{
			BuildSwitches(Mods[i], StateIni);

			if (!AnyLoads(Mods[i]))
				off++;

			if (Mods[i].from == Source::ModsFolder)
				inModsFolder++;
		}

		printfInfo(Show::Always, "Mods: %zu found (%zu in Content\\Mods), %zu turned off", Mods.size(), inModsFolder, off);
		if (!ExtraFolders.empty())
			printfInfo(Show::Always, "Mods: %zu folders added by plugins", ExtraFolders.size());
		RankMounts();
		AnalyzeLoading(lastGamePak);
	}

	const PakMod* Find(const std::string& key)
	{
		for (size_t i = 0; i < Mods.size(); i++)
		{
			if (Mods[i].szKey == key)
				return &Mods[i];
		}

		return nullptr;
	}

	const std::vector<PakMod>& List()
	{
		return Mods;
	}

	// Plugins add their folders while they start, after the hooks; the game mounts later still
	bool AddFolder(const wchar_t* path, const wchar_t* name)
	{
		if (scanned || !path || !name || !*path || !*name)
			return false;

		ExtraFolder folder = {};
		folder.szPath = path;
		folder.szName = name;
		ExtraFolders.push_back(folder);
		return true;
	}

	bool Ready()
	{
		scanned = true;
		Init();
		return true;
	}

	const std::wstring& Root(Source from)
	{
		if (from == Source::ModsFolder)
			return modsRoot;

		return paksRoot;
	}

	std::wstring FileOf(const PakMod& pakMod, const PakContainer& pak, const wchar_t* extension)
	{
		std::wstring modFolder = PathAppend(pakMod.szRoot, pakMod.szFolder);
		std::wstring pakFolder = PathAppend(modFolder, pak.szFolder);
		return PathAppend(pakFolder, pak.szName + extension);
	}

	bool IsDisabled(const wchar_t* pakPath)
	{
		if (!pakPath || DisabledKeys.empty())
			return false;

		std::wstring path = Lower(ForwardSlashes(pakPath));
		size_t marker = path.find(PAKS_MARKER);
		if (marker == std::wstring::npos)
			return false;

		std::wstring key = path.substr(marker + wcslen(PAKS_MARKER));
		size_t dot = key.rfind(L'.');
		if (dot != std::wstring::npos && key.find(L'/', dot) == std::wstring::npos)
			key.resize(dot);

		for (size_t i = 0; i < DisabledKeys.size(); i++)
		{
			if (DisabledKeys[i] == key)
			{
				printfInfo("Mods: Skipped %ls (turned off)", pakPath);
				return true;
			}
		}

		return false;
	}

	// Create a fake .pak mount to force the game to mount the .utoc
	void MountPak(void* pakPlatformFile, MountType* mount, const PakMod& pakMod, PakContainer& pak)
	{
		std::wstring pakPath = FileOf(pakMod, pak, L".pak");
		__int64 result = mount(pakPlatformFile, pakPath.c_str(), pak.order, nullptr, true);

		std::string name = Narrow(Join(pak.szFolder, pak.szName));

		if (pak.type == Kind::IoStoreOnly)
			printfInfo("Mods: Mounted %s: %s without a .pak, priority %u (%s)", pakMod.szKey.c_str(), name.c_str(), pak.order, result ? "pak layer too" : "IoStore only");
		else
			printfInfo("Mods: Mounted %s: %s, priority %u", pakMod.szKey.c_str(), name.c_str(), pak.order); // Result means nothing here, mods that load return 0 too

		if (!pak.szDescriptionInPak.empty() && MK12::LoadFileToString)
		{
			MK12UE::FString text = { nullptr, 0, 0 };
			if (MK12::LoadFileToString(&text, pak.szDescriptionInPak.c_str(), 0, 0) && text.Data)
				pak.szDescription = Trimmed(text.Data);

			if (text.Data && MK12::MemoryFree)
				MK12::MemoryFree(text.Data);
		}
	}

	bool CompareRank(const PakMod* a, const PakMod* b)
	{
		return a->mountRank < b->mountRank;
	}

	void MountOurs(void* pakPlatformFile, MountType* mount)
	{
		if (modsMounted || !pakPlatformFile || !mount)
			return;

		modsMounted = true;

		std::vector<PakMod*> inOrder;

		for (size_t i = 0; i < Mods.size(); i++)
		{
			if (AnyLoads(Mods[i]))
				inOrder.push_back(&Mods[i]);
		}

		std::sort(inOrder.begin(), inOrder.end(), CompareRank);

		for (size_t i = 0; i < inOrder.size(); i++)
		{
			PakMod* pakMod = inOrder[i];

			for (size_t j = 0; j < pakMod->paks.size(); j++)
			{
				PakContainer& pak = pakMod->paks[j];
				if (!pak.loads)
					printfInfo("Mods: Skipped %s: %s (turned off)", pakMod->szKey.c_str(), Narrow(Join(pak.szFolder, pak.szName)).c_str());
				else if (pakMod->from != Source::Paks || pak.type == Kind::IoStoreOnly)
					MountPak(pakPlatformFile, mount, *pakMod, pak);
			}
		}
	}

	static MK12::PakMountType* originalMount = nullptr;

	__int64 __fastcall PakMountProxy(void* pakPlatformFile, const wchar_t* pakFilename, uint32_t pakOrder, const wchar_t* mountPath, bool loadIndex)
	{
		MountOurs(pakPlatformFile, originalMount);

		const SdkHandlerList* skips = Events::List(Events::Id::MountSkip);
		for (int32_t i = 0; i < skips->count; i++)
		{
			if (((SdkMountSkipType*)skips->items[i].function)(pakFilename, skips->items[i].context))
				return false;
		}

		return originalMount(pakPlatformFile, pakFilename, pakOrder, mountPath, loadIndex);
	}

	int PakModsMountSkip(const wchar_t* pakPath, void*)
	{
		return IsDisabled(pakPath);
	}

	bool Hook()
	{
		printf("\n==PakModsHooks==\n");
		// Init(); // Scanned in Ready, once the plugins added their folders
		Events::AddHandler(Events::Id::MountSkip, (void*)PakModsMountSkip, nullptr, Events::Priority::Default);

		uint64_t mountStart = GamePatcher->ResolvePattern(PatternsMgr->pPakMount, "PakMount");
		MK12::PakMount = (MK12::PakMountType*)mountStart;
		if (!mountStart || !GamePatcher->ProxyFunctionAt(mountStart, PakMountProxy, &originalMount, "PakMount"))
		{
			printfError("Pak Mods not working!");
			return false;
		}

		printfSuccess("Pak Mods On");
		return true;
	}
}
