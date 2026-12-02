#pragma once
#include <cstdint>

namespace MK12 {
	class FText;
}

namespace Text {
	MK12::FText* GameFindText(MK12::FText* out, const wchar_t* table, const wchar_t* key);
	bool Hook(uint64_t findTextStart, uint64_t findTextPlatformStart);
}
