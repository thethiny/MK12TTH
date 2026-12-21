#pragma once
#include "sdk/game/ue_mk.h"
#include <cstdint>

namespace Input {
	bool GamePressed(void* player, int32_t input, MK12UE::FString* id, uint32_t flags);
	void Hook();
}
