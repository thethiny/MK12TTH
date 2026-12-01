#pragma once
#include <cstdint>

namespace MK12 {
	class USettingsScreen;
	struct FPauseEntry;
	template <typename T>
	class TArray;
}

namespace PauseMenu {
	constexpr const wchar_t* EntryKey = L"MOD SETTINGS";
	constexpr const wchar_t* AfterKey = L"CharacterControls";

	void OnEntriesCollected(MK12::TArray<MK12::FPauseEntry>* entries);
	void OnPanelSetUp(MK12::USettingsScreen* screen, void* player, int64_t mode);
	void OnPauseClosed(void* pause);
	void Tick();
}
