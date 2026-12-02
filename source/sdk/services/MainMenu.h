#pragma once
#include "sdk/game/MenuActions.h"
#include <cstdint>

namespace MK12 {
	struct FSettingsTab;
}

struct SdkMainMenuEntry {
	const wchar_t*					szKey;
	const wchar_t*					szDescription;
	int32_t							id;
	const MenuActions::ActionWrap*	Wrap;
	MenuActions::CallbackType*		onShown;
};

typedef const SdkMainMenuEntry*	(SdkMainMenuEntryType)(void* context);

namespace MainMenu {
	bool AddEntry(SdkMainMenuEntryType* entry, void* context, int32_t priority);
	void CopyTabs(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB);
}
