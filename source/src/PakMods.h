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
	};

	// .pak, .utoc/.ucas or both
	struct Container {
		std::wstring	Folder;
		std::wstring	Name;				// No extension
		Kind			Type = Kind::Pak;
		uint32_t		Order = 0;			// Game uses 3
		bool			bLoads = true;
		std::wstring	DescriptionInPak;
		std::wstring	Description;
	};

	// Per pak and per folder that has more than one pak
	struct Switch {
		std::string		Key;
		std::wstring	Path;
		std::wstring	Name;
		bool			bFolder = false;
		int				Depth = 1;
		size_t			Pak = 0;			// Index in Paks
		bool			bEnabled = true;
		std::wstring	Description;
	};

	// Sort by priority, tiebreaker is first loaded, which in MK1 is by Windows Sort
	struct Override {
		std::string	Key;
		size_t		Files = 0;
	};
	struct LoadInfo {
		bool					bContentsRead = false;
		size_t					Files = 0;
		size_t					Lost = 0;
		std::vector<Override>	LostTo;						// Strongest first
		std::vector<Override>	WinsOver;
		bool					bAssetsInPakOnly = false;	// Assets only load from .utoc/.ucas
		bool					bAfterGameFiles = false;
		std::wstring			LastGamePak;
	};

	struct Mod {
		std::wstring			Name;
		std::wstring			Folder;
		std::string				Key;				// State file key
		Source					From = Source::Paks;
		std::vector<Container>	Paks;
		Kind					Type = Kind::Pak;
		bool					bEnabled = true;
		int						Priority = -1;		// _P<number>
		std::vector<Switch>		Switches;			// Parents first
		std::wstring			Description;
		int						MountRank = 0;		// 0 wins (noob)
		LoadInfo				Load;
	};
	const Mod* Find(const std::string& Key);
	bool AnyLoads(const Mod& mod);

	void Init(); // Before the game mounts
	const std::vector<Mod>& List();
	const std::wstring& Root(Source From);
	std::wstring FileOf(const Mod& mod, const Container& Pak, const wchar_t* Extension);
	std::wstring PathAppend(const std::wstring& Path, const std::wstring& Part);

	bool IsDisabled(const wchar_t* PakPath); // true skips the pak

	typedef __int64(__fastcall MountType)(void* PakPlatformFile, const wchar_t* PakFilename, uint32_t PakOrder, const wchar_t* MountPath, bool bLoadIndex);
	// On the game's first mount, global.utoc is open by then and we get the PakPlatformFile
	void MountOurs(void* PakPlatformFile, MountType* Mount);
}
