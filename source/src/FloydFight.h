#pragma once
#include <vector>
#include <cstdint>

namespace FloydFight {
	struct Option {
		const wchar_t*	Label;
		const char*		Value;
	};
	constexpr int GAME = 0;
	constexpr const char* LEVEL_KEY = "szFloydLevel";
	constexpr const char* RETRIES_KEY = "szFloydRetries";

	const std::vector<Option>& LevelOptions();
	const std::vector<Option>& RetryOptions();
	int PickedLevel();
	int PickedRetries();
	void PickLevel(int Index);
	void PickRetries(int Index);
	void SpawnTower();

	bool MoveTowerSlot(int64_t NowTicks, int64_t GameStart, int64_t GameEnd, int64_t& Start, int64_t& End);

	bool IsReady();
	void SetRetryLimit(uint32_t* GameRetries);
	bool OverrideLevel(uint8_t GameLevel, uint8_t& Out);
}
