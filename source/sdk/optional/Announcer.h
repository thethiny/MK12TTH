#pragma once
#include <vector>
#include <cstdint>

namespace MK12 {
	class FString;
}

namespace Announcer {
	struct AnnouncerOption {
		const wchar_t*	szLabel;
		const char*		szValue;
	};
	constexpr int GAME = 0;
	constexpr int AUTO = 1;
	constexpr const char* LIVE_KEY = "szAnnouncer";

	const std::vector<AnnouncerOption>& Options();
	int Picked();
	void Pick(int index);

	bool IsReady();
	void OnFightStartup();
	bool OnLadderReroll();
	void OnMenuApplied(void* audioSettings);
	bool Hook();
}
