#include "../sdk/game/mkutils.h"

#include "../sdk/core/Events.h"
#include "../sdk/core/HookInfo.h"
#include "../sdk/core/IniReader.h"
#include "../sdk/core/StateFile.h"
#include "../sdk/game/mk12.h"
#include "../sdk/game/MenuActions.h"
#include "../sdk/services/PakMods.h"
#include "../sdk/services/MainMenu.h"
#include "../sdk/services/GameToast.h"
#include "../sdk/services/GameMessageBox.h"
#include "ModMenu.h"
#include "Changelog.h"
#include "ModSettings.h"
#include <cwchar>
#include <vector>
#include <cstring>
#include <algorithm>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

namespace ModMenu {
	// Run a copy of the Settings action through our vtable
	// Wait until the player backs out
	void OpenOwnMenu()
	{
		ModSettings::SetOwnMenu(true);
	}

	void CloseOwnMenu()
	{
		ModSettings::SetOwnMenu(false);
	}

	static const MenuActions::ActionWrap OwnMenu = { OpenOwnMenu, CloseOwnMenu };

	constexpr const char* LAST_VERSION_KEY = "szLastVersion";
	constexpr const char* LAST_BUILD_KEY = "szLastBuild";

	std::string BuildStamp()
	{
		// Get build time from PE header
		IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)((BYTE*)&__ImageBase + __ImageBase.e_lfanew);

		char stamp[16] = {};
		snprintf(stamp, sizeof(stamp), "%08X", (unsigned int)nt->FileHeader.TimeDateStamp);
		return stamp;
	}

	void ShowWhatsNew()
	{
		GameMessageBox::Confirm(Changelog::Current, nullptr, std::wstring(HookInfo.szWideName) + L" " + ModSettings::ModVersion());
	}

	void AnnounceLoaded()
	{
		// Runs once the first time the main menu is built and after a new version or build ACCEPT shows what's new
		static bool isAnnounced = false;
		if (isAnnounced)
			return;

		isAnnounced = true;

		const std::vector<PakMods::PakMod>& mods = PakMods::List();

		size_t loaded = 0;

		for (size_t i = 0; i < mods.size(); i++)
		{
			if (mods[i].bEnabled)
				loaded++;
		}

		std::wstring title = std::wstring(HookInfo.szWideName) + L" " + ModSettings::ModVersion();

		std::wstring modsText = L"Loaded mods " + std::to_wstring(loaded) + L"/" + std::to_wstring(mods.size());

		CIniReader State((char*)StateFile::FileName());
		char* last = State.ReadString((char*)StateFile::FIRST_RUN, (char*)LAST_VERSION_KEY, "");
		char* lastBuild = State.ReadString((char*)StateFile::FIRST_RUN, (char*)LAST_BUILD_KEY, "");

		const std::wstring& modVersion = ModSettings::ModVersion();

		std::string version;

		for (size_t i = 0; i < modVersion.size(); i++)
			version += (char)modVersion[i]; // Digits and dots

		std::string build = BuildStamp();

		bool isNew = version != last;

		bool isFirst = !*last;
		bool isRebuilt = build != lastBuild; // Older state files have no build saved so it counts as changed once for first run
		delete[] last;
		delete[] lastBuild;

		if (!isNew && !isRebuilt)
		{
			GameToast::Show(title, modsText); // Already shown for this build so no buttons
			return;
		}

		State.WriteString((char*)StateFile::FIRST_RUN, (char*)LAST_BUILD_KEY, (char*)build.c_str());

		if (isNew)
		{
			State.WriteString((char*)StateFile::FIRST_RUN, (char*)LAST_VERSION_KEY, (char*)version.c_str());

			if (isFirst)
				title += L" installed";
			else
				title += L" updated";
		}

		GameToast::Show(title, modsText + L". Open changelog?", ShowWhatsNew);
	}

	SdkMainMenuEntry OwnEntry = {};

	const SdkMainMenuEntry* GetOwnEntry(void*)
	{
		if (!ModSettings::HasOwnMenu())
			return nullptr;

		OwnEntry.szKey = HookInfo.szMainMenuEntry;
		OwnEntry.szDescription = HookInfo.szMainMenuDescription;
		OwnEntry.id = HookInfo.mainMenuEntryId;
		OwnEntry.Wrap = &OwnMenu;
		OwnEntry.onShown = AnnounceLoaded;
		return &OwnEntry;
	}

	void AddEntry()
	{
		MainMenu::AddEntry(GetOwnEntry, nullptr, Events::Priority::Default);
	}
}
