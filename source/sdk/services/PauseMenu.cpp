#include "../game/mkutils.h"

#include "../../app/ModSettings.h"
#include "../core/HookInfo.h"
#include "../game/mk12.h"
#include "../settings/eSettingsManager.h"
#include "GameState.h"
#include "PauseMenu.h"
#include <cwchar>
#include <cstring>

namespace PauseMenu {
	constexpr const wchar_t*	PANEL_CLASS			= L"/Game/Disk/Shared/UI/UISettings/PauseGenericSettings.PauseGenericSettings_C"; // Did not find a way to dynamically retrieve this
	constexpr uint32_t			PANEL_ENABLED		= 0x40;
	constexpr uint32_t			PANEL_VOICE_CHAT	= 0x41;
	constexpr uint32_t			PANEL_KEEP_SCREEN	= 0x42;
	constexpr int				SLOT_GET_TAB		= 0x280 / 8;
	constexpr int				SLOT_CLONE			= 8;
	constexpr uint32_t			OBJECT_OUTER		= 0x20;
	constexpr int32_t			KontrolsOrder		= 49;
	static void* const			ANY_PACKAGE			= (void*)-1;

	typedef void(__fastcall CloneType)(void* self, MK12::FMenuEntryCallback* destination);
	typedef MK12::FSettingsTab*(__fastcall GetTabType)(void* self, MK12::FSettingsTab* out);

	static void*	panelClass		= nullptr;
	static bool		panelClassTried	= false;
	static void*	pauseScreen		= nullptr;
	static void*	ourPanel		= nullptr;

	void Forget()
	{
		pauseScreen = nullptr;
		ourPanel = nullptr;
	}

	bool IsReady()
	{
		return panelClass && MK12::StaticConstructObject && MK12::TransientPackage && MK12::GrowPauseEntries && MK12::GameAlloc
			&& MK12::PanelHolderConstruct && MK12::MenuEntryConstruct && MK12::SettingsTabConstruct && MK12::SettingsTabDestruct;
	}

	void LoadPanelClass()
	{
		if (panelClassTried || !GameState::IsMainMenuUp() || !MK12::StaticFindObject || !MK12::StaticLoadObject)
			return;

		panelClassTried = true;

		void* anyClass = MK12::StaticFindObject(nullptr, ANY_PACKAGE, L"/Script/CoreUObject.Object", false);
		void* loadedClass = nullptr;
		if (anyClass)
			loadedClass = MK12::StaticLoadObject(anyClass, nullptr, PANEL_CLASS, nullptr, 0, nullptr, true, nullptr);

		if (loadedClass && MK12::KeepLoaded(loadedClass))
			panelClass = loadedClass;
		else
			printfWarning("Pause Menu: No MOD SETTINGS in the pause menu (its panel didn't load)");
	}

	int32_t FindKontrols(MK12::TArray<MK12::FPauseEntry>* entries)
	{
		for (int32_t i = 0; i < entries->ElementsCount; i++)
		{
			MK12::TArray<MK12::FMenuEntry>* labels = &entries->Data[i].Tab.Entries;
			if (labels->ElementsCount == 1 && labels->Data[0].Key.Data && !wcscmp(labels->Data[0].Key.Data, AfterKey) && entries->Data[i].PanelHolder)
				return i;
		}

		return -1;
	}

	void* MakePanel()
	{
		MK12::FConstructObjectParams params = {};
		params.Class = panelClass;
		params.Outer = MK12::TransientPackage();
		char* panel = (char*)MK12::StaticConstructObject(&params);
		if (!panel)
			return nullptr;

		panel[PANEL_ENABLED] = 1;
		panel[PANEL_VOICE_CHAT] = 0;
		panel[PANEL_KEEP_SCREEN] = 0;
		return panel;
	}

	bool MakeLabel(void* panel, MK12::FMenuEntry* label)
	{
		MK12::FSettingsTab tab = {};
		((GetTabType*)(*(void***)panel)[SLOT_GET_TAB])(panel, &tab);

		bool made = false;

		if (tab.Entries.ElementsCount == 1 && tab.Entries.Data[0].OnPick)
		{
			MK12::FMenuEntry* source = &tab.Entries.Data[0];

			MK12::FMenuEntryCallback onPick;
			((CloneType*)(*(void***)source->OnPick)[SLOT_CLONE])(source->OnPick, &onPick);
			if (onPick.Instance)
			{
				MK12::MenuEntryConstruct(label, HookInfo.szPauseEntry, &onPick);
				label->bLocalized = false;
				label->FlagsA = source->FlagsA;
				label->FlagsB = source->FlagsB;
				made = true;
			}
		}

		MK12::SettingsTabDestruct(&tab);
		return made;
	}

	void OnEntriesCollected(MK12::TArray<MK12::FPauseEntry>* entries)
	{
		Forget();

		if (!entries || !IsReady() || GameState::IsOnline() || !ModSettings::HasInGameRows())
			return;

		void* screen = (char*)entries - MK12::PauseEntriesOffset;

		void* panel = MakePanel();

		MK12::FMenuEntry label = {};
		if (!panel || !MakeLabel(panel, &label))
			return;

		void* memory = MK12::GameAlloc(MK12::PanelHolderSize);
		if (!memory)
			return;

		void* holder = MK12::PanelHolderConstruct(memory, panel);
		if (!holder)
			return;

		MK12::FPauseEntry ours = {};
		MK12::SettingsTabConstruct(&ours.Tab, &label, KontrolsOrder);
		ours.PanelHolder = holder;

		int32_t kontrols = FindKontrols(entries);

		int32_t old = entries->ElementsCount++;

		if (entries->ElementsCount > entries->Size)
			MK12::GrowPauseEntries(entries, old);

		int32_t at = kontrols + 1;
		memmove(&entries->Data[at + 1], &entries->Data[at], (size_t)(old - at) * sizeof(MK12::FPauseEntry));
		memcpy(&entries->Data[at], &ours, sizeof(ours));
		pauseScreen = screen;
		ourPanel = panel;

		if (SettingsMgr->ShouldLog(Log::Debug))
			printf("Pause Menu: MOD SETTINGS added %s\n", kontrols >= 0 ? "after KONTROLS" : "first");
	}

	void OnPanelSetUp(MK12::USettingsScreen* screen, void* player, int64_t mode)
	{
		if (!screen || !ourPanel || *(void**)((char*)screen + OBJECT_OUTER) != ourPanel)
			return;

		ModSettings::OnPausePanelSetUp(screen);

		if (SettingsMgr->ShouldLog(Log::Debug))
			printf("Pause Menu: MOD SETTINGS panel set up\n");
	}

	void OnPauseClosed(void* pause)
	{
		if (!pause || pause != pauseScreen)
			return;

		if (SettingsMgr->ShouldLog(Log::Debug))
			printf("Pause Menu: the pause menu with our entry closed\n");

		Forget();
	}

	void Tick()
	{
		LoadPanelClass();

		if (pauseScreen && (GameState::IsLoading() || GameState::IsMainMenuUp()))
			Forget();
	}
}
