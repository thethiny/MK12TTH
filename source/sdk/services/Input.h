#pragma once
#include <cstdint>

namespace MK12 {
	class FString;
}

namespace Input {
	bool GamePressed(void* player, int32_t input, MK12::FString* id, uint32_t flags);
	void Hook();
}
