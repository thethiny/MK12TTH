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

	void OnEntriesCollected(MK12::TArray<MK12::FPauseEntry>* Entries);
	void OnPanelSetUp(MK12::USettingsScreen* Screen, void* Player, int64_t Mode);
	void OnPauseClosed(void* Pause);
	void Tick();
}
