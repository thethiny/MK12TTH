#pragma once
#include <vector>
#include <cstdint>

namespace FloydFight {
	struct FloydFightOption {
		const wchar_t*	szLabel;
		const char*		szValue;
	};
	constexpr int GAME = 0;
	constexpr const char* LEVEL_KEY = "szFloydLevel";
	constexpr const char* RETRIES_KEY = "szFloydRetries";

	const std::vector<FloydFightOption>& LevelOptions();
	const std::vector<FloydFightOption>& RetryOptions();
	int PickedLevel();
	int PickedRetries();
	void PickLevel(int index);
	void PickRetries(int index);
	void SpawnTower();

	bool MoveTowerSlot(int64_t nowTicks, int64_t gameStart, int64_t gameEnd, int64_t& start, int64_t& end);

	bool IsReady();
	void SetRetryLimit(uint32_t* gameRetries);
	bool OverrideLevel(uint8_t gameLevel, uint8_t& out);
	bool Hook();
}
