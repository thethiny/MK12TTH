#include "mkutils.h"

#include "../IniReader.h"
#include "mk12.h"
#include "ModMenu.h"
#include "PakMods.h"
#include "Changelog.h"
#include "GameToast.h"
#include "StateFile.h"
#include "MenuActions.h"
#include "ModSettings.h"
#include "GameMessageBox.h"
#include <cwchar>
#include <vector>
#include <cstring>
#include <algorithm>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

namespace ModMenu {
	constexpr const wchar_t* SETTINGS_KEY = L"Settings"; // The game's Settings entry and our entry goes right after it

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

	static const MenuActions::Wrap OwnMenu = { OpenOwnMenu, CloseOwnMenu };

	void SetGameString(MK12::FString& Out, const wchar_t* Text)
	{
		int32_t Count = (int32_t)wcslen(Text) + 1;
		MK12::StringReserve(&Out, Count);
		memcpy(Out.Data, Text, Count * sizeof(wchar_t));
		Out.Count = Count;
	}

	constexpr const char* LAST_VERSION_KEY = "szLastVersion";
	constexpr const char* LAST_BUILD_KEY = "szLastBuild";

	std::string BuildStamp()
	{
		// Get build time from PE header
		IMAGE_NT_HEADERS* Nt = (IMAGE_NT_HEADERS*)((BYTE*)&__ImageBase + __ImageBase.e_lfanew);

		char Stamp[16] = {};
		snprintf(Stamp, sizeof(Stamp), "%08X", (unsigned int)Nt->FileHeader.TimeDateStamp);
		return Stamp;
	}

	void ShowWhatsNew()
	{
		GameMessageBox::Confirm(Changelog::Current, nullptr, L"MK12TTH " + ModSettings::ModVersion());
	}

	void AnnounceLoaded()
	{
		// Runs once the first time the main menu is built and after a new version or build ACCEPT shows what's new
		static bool bAnnounced = false;
		if (bAnnounced)
			return;

		bAnnounced = true;

		const std::vector<PakMods::Mod>& Mods = PakMods::List();

		size_t Loaded = 0;

		for (size_t i = 0; i < Mods.size(); i++)
		{
			if (Mods[i].bEnabled)
				Loaded++;
		}

		std::wstring Title = L"MK12TTH " + ModSettings::ModVersion();

		std::wstring ModsText = L"Loaded mods " + std::to_wstring(Loaded) + L"/" + std::to_wstring(Mods.size());

		CIniReader State((char*)StateFile::FileName());
		char* Last = State.ReadString((char*)StateFile::FIRST_RUN, (char*)LAST_VERSION_KEY, "");
		char* LastBuild = State.ReadString((char*)StateFile::FIRST_RUN, (char*)LAST_BUILD_KEY, "");

		const std::wstring& ModVersion = ModSettings::ModVersion();

		std::string Version;

		for (size_t i = 0; i < ModVersion.size(); i++)
			Version += (char)ModVersion[i]; // Digits and dots

		std::string Build = BuildStamp();

		bool bNew = Version != Last;

		bool bFirst = !*Last;
		bool bRebuilt = Build != LastBuild; // Older state files have no build saved so it counts as changed once for first run
		delete[] Last;
		delete[] LastBuild;

		if (!bNew && !bRebuilt)
		{
			GameToast::Show(Title, ModsText); // Already shown for this build so no buttons
			return;
		}

		State.WriteString((char*)StateFile::FIRST_RUN, (char*)LAST_BUILD_KEY, (char*)Build.c_str());

		if (bNew)
		{
			State.WriteString((char*)StateFile::FIRST_RUN, (char*)LAST_VERSION_KEY, (char*)Version.c_str());
			Title += bFirst ? L" installed" : L" updated";
		}

		GameToast::Show(Title, ModsText + L". ACCEPT shows what's new.", ShowWhatsNew);
	}

	int FindSettings(MK12::FSettingsTab* Tabs, int32_t Count)
	{
		for (int32_t i = 0; i < Count; i++)
		{
			MK12::TArray<MK12::FMenuEntry>& Entries = Tabs[i].Entries;
			if (Entries.ElementsCount == 1 && Entries.Data[0].Key.Data && !wcscmp(Entries.Data[0].Key.Data, SETTINGS_KEY))
				return i;
		}

		return -1;
	}

	void CopyMainMenuTabs(void* Out, MK12::FSettingsTab* Tabs, int32_t Count, int32_t ExtraA, int32_t ExtraB)
	{
		int Settings = ModSettings::HasOwnMenu() ? FindSettings(Tabs, Count) : -1;
		MK12::FMenuEntry* SettingsEntry = Settings >= 0 ? &Tabs[Settings].Entries.Data[0] : nullptr;

		MK12::FMenuEntryCallback OnPick;
		if (!SettingsEntry || !MenuActions::Clone(SettingsEntry->OnPick, &OwnMenu, OnPick))
		{
			MK12::MainMenuCopyTabs(Out, Tabs, Count, ExtraA, ExtraB);
			return;
		}

		MK12::FMenuEntry Entry = {};
		MK12::MenuEntryConstruct(&Entry, EntryKey, &OnPick);
		Entry.bLocalized = false; // has description
		SetGameString(Entry.Description, EntryDescription);
		Entry.FlagsA = SettingsEntry->FlagsA;
		Entry.FlagsB = SettingsEntry->FlagsB;

		std::vector<MK12::FSettingsTab> WithOurs(Tabs, Tabs + Count);
		WithOurs.insert(WithOurs.begin() + Settings + 1, MK12::FSettingsTab{});
		MK12::FSettingsTab& Ours = WithOurs[Settings + 1];
		MK12::SettingsTabConstruct(&Ours, &Entry, EntryId);

		MK12::MainMenuCopyTabs(Out, WithOurs.data(), (int32_t)WithOurs.size(), ExtraA, ExtraB);
		MK12::SettingsTabDestruct(&Ours);
		AnnounceLoaded();
	}
}
