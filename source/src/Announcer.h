#pragma once
#include <vector>
#include <cstdint>

namespace MK12 {
	class FString;
}

namespace Announcer {
	struct Option {
		const wchar_t*	Label;
		const char*		Value;
	};
	constexpr int GAME = 0;
	constexpr int AUTO = 1;
	constexpr const char* LIVE_KEY = "szAnnouncer";

	const std::vector<Option>& Options();
	int Picked();
	void Pick(int Index);

	bool IsReady();
	void OnFightStartup();
	bool OnLadderReroll();
	void OnMenuApplied(void* AudioSettings);
}
