#pragma once
#include <cstdint>

namespace AttractMode {
	constexpr int32_t GameSeconds = 30;
	constexpr int32_t Never = 0;

	bool Init(uint64_t limitAddress);
	bool IsReady();
	void InitTitle();
	bool IsTitleReady();
	int32_t FromIni(const char* value);
	int32_t Delay();
	void SetDelay(int32_t seconds);

	bool ShouldRestartTimer();
	void Tick();
	bool Hook();
}
