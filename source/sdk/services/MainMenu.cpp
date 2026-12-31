#include "sdk/game/mkutils.h"
#include "MainMenu.h"

#include "sdk/core/Events.h"
#include "sdk/core/HookInfo.h"
#include "sdk/game/mk12.h"
#include <cwchar>
#include <vector>
#include <cstring>

namespace MainMenu {
	constexpr const wchar_t* SETTINGS_KEY = L"Settings"; // The game's Settings entry and our entry goes right after it

	void SetGameString(MK12UE::FString* out, const wchar_t* text)
	{
		int32_t count = (int32_t)wcslen(text) + 1;
		MK12::StringReserve(out, count);
		memcpy(out->Data, text, count * sizeof(wchar_t));
		out->Count = count;
	}

	int FindSettings(MK12::FSettingsTab* tabs, int32_t count)
	{
		for (int32_t i = 0; i < count; i++)
		{
			MK12UE::TArray<MK12::FMenuEntry>* entries = &tabs[i].Entries;
			if (entries->ElementsCount == 1 && entries->Data[0].Key.Data && !wcscmp(entries->Data[0].Key.Data, SETTINGS_KEY))
				return i;
		}

		return -1;
	}

	bool AddEntry(SdkMainMenuEntryType* entry, void* context, int32_t priority)
	{
		return Events::AddHandler(Events::Id::MainMenuEntries, (void*)entry, context, priority);
	}

	struct PluginEntry {
		std::string					szPlugin;
		std::wstring				szTitle;
		std::wstring				szDescription;
		MenuActions::ActionHooks	Hooks;
		SdkMainMenuEntry			Entry;
	};
	static std::vector<PluginEntry*> PluginEntries; // Never freed so the game's menu keep their pointer

	const SdkMainMenuEntry* GetPluginEntry(void* context)
	{
		return &((PluginEntry*)context)->Entry;
	}

	bool AddPluginEntry(const char* plugin, const wchar_t* title, const wchar_t* description, MenuActions::CallbackType* onPick)
	{
		if (!plugin || !title || !*title || !onPick)
			return false;

		PluginEntry* added = new PluginEntry;
		added->szPlugin = plugin;
		added->szTitle = title;
		added->szDescription = description ? description : L"";
		added->Hooks.runBefore = onPick;
		added->Hooks.runAfter = nullptr;
		added->Hooks.replacesGame = true;
		added->Entry.szKey = added->szTitle.c_str();
		added->Entry.szDescription = added->szDescription.c_str();
		added->Entry.id = HookInfo.mainMenuEntryId + 1 + (int32_t)PluginEntries.size();
		added->Entry.Hooks = &added->Hooks;
		added->Entry.onShown = nullptr;
		PluginEntries.push_back(added);
		return Events::AddHandlerFor(added->szPlugin.c_str(), Events::Id::MainMenuEntries, (void*)GetPluginEntry, added, Events::Priority::Default + 1);
	}

	void CopyTabs(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB)
	{
		const SdkHandlerList* handlers = Events::List(Events::Id::MainMenuEntries);

		std::vector<const SdkMainMenuEntry*> wanted;

		for (int32_t i = 0; i < handlers->count; i++)
		{
			const SdkMainMenuEntry* wantedEntry = ((SdkMainMenuEntryType*)handlers->items[i].function)(handlers->items[i].context);
			if (wantedEntry)
				wanted.push_back(wantedEntry);
		}

		int settings = -1;
		if (!wanted.empty())
			settings = FindSettings(tabs, count);

		std::vector<MK12::FSettingsTab> withOurs;
		std::vector<const SdkMainMenuEntry*> shown;

		if (settings >= 0)
		{
			MK12::FMenuEntry* settingsEntry = &tabs[settings].Entries.Data[0];
			withOurs.assign(tabs, tabs + count);

			for (size_t i = 0; i < wanted.size(); i++)
			{
				MK12::FMenuEntryCallback onPick;
				if (!MenuActions::Clone(settingsEntry->OnPick, wanted[i]->Hooks, &onPick))
					continue;

				MK12::FMenuEntry entry = {};
				MK12::MenuEntryConstruct(&entry, wanted[i]->szKey, &onPick);
				entry.bLocalized = false; // has description
				SetGameString(&entry.Description, wanted[i]->szDescription);
				entry.FlagsA = settingsEntry->FlagsA;
				entry.FlagsB = settingsEntry->FlagsB;

				size_t at = settings + 1 + shown.size();
				withOurs.insert(withOurs.begin() + at, MK12::FSettingsTab{});
				MK12::SettingsTabConstruct(&withOurs[at], &entry, wanted[i]->id);
				shown.push_back(wanted[i]);
			}
		}

		if (shown.empty())
			MK12::MainMenuCopyTabs(out, tabs, count, extraA, extraB);
		else
			MK12::MainMenuCopyTabs(out, withOurs.data(), (int32_t)withOurs.size(), extraA, extraB);

		for (size_t i = 0; i < shown.size(); i++)
		{
			MK12::SettingsTabDestruct(&withOurs[settings + 1 + i]);

			if (shown[i]->onShown)
				shown[i]->onShown();
		}

		Events::Notify(Events::Id::MainMenuBuilt);
	}
}
