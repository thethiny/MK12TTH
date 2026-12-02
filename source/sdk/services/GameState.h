#pragma once
#include <cstdint>

namespace GameState {
	bool IsReady();
	bool HasModeManager();
	bool IsOnline();
	bool IsLoading();
	bool CanShowUI();
	bool IsMainMenuUp();
	uint32_t MainMenuEntries();

	void Tick();
	bool Hook();
}
