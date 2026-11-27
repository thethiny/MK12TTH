#pragma once
#include <cstdint>

namespace MK12 {
	struct FSettingsTab;
}

// Add MODS as a menu entry before the quit button
namespace ModMenu {
	constexpr const wchar_t* EntryKey = L"MODS"; // The label is shown as is
	constexpr const wchar_t* EntryDescription = L"Pak mods, live MK12TTH features, logging and your profile info.";
	constexpr int32_t EntryId = 50; // The game doesn't read it

	void CopyMainMenuTabs(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB);
}
