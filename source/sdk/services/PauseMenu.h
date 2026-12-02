#pragma once
#include <cstdint>

namespace MK12 {
	class USettingsScreen;
	struct FPauseEntry;
	template <typename T>
	class TArray;
}

namespace PauseMenu {
	typedef bool (HasRowsType)();
	typedef void (PanelSetUpType)(MK12::USettingsScreen* screen);
}

struct SdkPausePage {
	PauseMenu::HasRowsType*		hasRows;
	PauseMenu::PanelSetUpType*	onPanelSetUp;
};

namespace PauseMenu {
	constexpr const wchar_t* AfterKey = L"CharacterControls";

	void OnEntriesCollected(MK12::TArray<MK12::FPauseEntry>* entries);
	void OnPanelSetUp(MK12::USettingsScreen* screen, void* player, int64_t mode);
	void OnPauseClosed(void* pause);
	void Tick();
	void SetPage(const SdkPausePage* page);
	bool Hook();
}
