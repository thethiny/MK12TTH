#pragma once
#include "sdk/game/ue_mk.h"
#include <cstdint>

namespace Text {
	MK12UE::FText* GameFindText(MK12UE::FText* out, const wchar_t* table, const wchar_t* key);
	bool Hook(uint64_t findTextStart, uint64_t findTextPlatformStart);
}
