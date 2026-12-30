#pragma once
#include <string>
#include <vector>
#include <cstdint>

// Content\Mods: mounted by us, one folder per mod, _P<number> changes the priority.
// Content\Paks: mounted by the game.
// Content\<other>: for other mods that use this as an SDK
// Turning a mod off needs a restart
namespace PakMods {
	enum class Kind {
		Pak,			// pak only
		IoStore,		// utoc/ucas + pak
		IoStoreOnly,	// No pak, faked instead
	};

	enum class Source {
		ModsFolder,		// Custom paks
		Paks,			// Game paks
		ExtraFolder,	// A folder added by a plugin, works like Content\Mods
	};

	// .pak, .utoc/.ucas or both
	struct PakContainer {
		std::wstring	szFolder;
		std::wstring	szName;				// No extension
		Kind			type = Kind::Pak;
		uint32_t		order = 0;			// Game uses 3
		bool			loads = true;
		std::wstring	szDescriptionInPak;
		std::wstring	szDescription;
	};

	// Per pak and per folder that has more than one pak
	struct PakSwitch {
		std::string		szKey;
		std::wstring	szPath;
		std::wstring	szName;
		bool			isFolder = false;
		int				depth = 1;
		size_t			pak = 0;			// Index in Paks
		bool			bEnabled = true;
		std::wstring	szDescription;
	};

	// Sort by priority, tiebreaker is first loaded, which in MK1 is by Windows Sort
	struct PakOverride {
		std::string	szKey;
		size_t		files = 0;
	};
	struct PakLoadInfo {
		bool						contentsRead = false;
		size_t						files = 0;
		size_t						lost = 0;
		std::vector<PakOverride>	lostTo;						// Strongest first
		std::vector<PakOverride>	winsOver;
		bool						assetsInPakOnly = false;	// Assets only load from .utoc/.ucas
		bool						afterGameFiles = false;
		std::wstring				szLastGamePak;
	};

	struct PakMod {
		std::wstring				szName;
		std::wstring				szFolder;
		std::string					szKey;			// State file key
		Source						from = Source::Paks;
		std::wstring				szRoot;			// The folder it's in
		std::wstring				szRootName;		// Shown to the user, e.g. Content\Mods
		std::vector<PakContainer>	paks;
		Kind						type = Kind::Pak;
		bool						bEnabled = true;
		int							priority = -1;	// _P<number>
		std::vector<PakSwitch>		switches;		// Parents first
		std::wstring				szDescription;
		int							mountRank = 0;	// 0 wins (noob)
		PakLoadInfo					load;
	};
	const PakMod* Find(const std::string& key);
	bool AnyLoads(const PakMod& pakMod);

	void Init(); // Before the game mounts
	bool AddFolder(const wchar_t* path, const wchar_t* name); // Only before Ready, name is shown and starts its mods' keys
	bool Ready(); // Scans every folder once, after the plugins added theirs
	const std::vector<PakMod>& List();
	const std::wstring& Root(Source from);
	std::wstring FileOf(const PakMod& pakMod, const PakContainer& pak, const wchar_t* extension);
	std::wstring PathAppend(const std::wstring& path, const std::wstring& part);

	bool IsDisabled(const wchar_t* PakPath); // true skips the pak

	typedef __int64(__fastcall MountType)(void* pakPlatformFile, const wchar_t* pakFilename, uint32_t pakOrder, const wchar_t* mountPath, bool loadIndex);
	// On the game's first mount, global.utoc is open by then and we get the PakPlatformFile
	void MountOurs(void* pakPlatformFile, MountType* mount);

	bool Hook();
}
