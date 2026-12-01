#pragma once
#include <cstdint>

namespace MK12 {
	struct FSettingsTab;
}

// Add MODS as a menu entry before the quit button
namespace ModMenu {
	void CopyMainMenuTabs(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB);
}
