#pragma once
#include "sdk/game/mk12.h"
#include "sdk/game/MenuActions.h"
#include <cstdint>

struct SdkMainMenuEntry {
	const wchar_t*					szKey;
	const wchar_t*					szDescription;
	int32_t							id;
	const MenuActions::ActionHooks*	Hooks;
	MenuActions::CallbackType*		onShown;
};

typedef const SdkMainMenuEntry*	(SdkMainMenuEntryType)(void* context);

namespace MainMenu {
	bool AddEntry(SdkMainMenuEntryType* entry, void* context, int32_t priority);
	bool AddPluginEntry(const char* plugin, const wchar_t* title, const wchar_t* description, MenuActions::CallbackType* onPick); // Shown after MODS
	void CopyTabs(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB);
}
