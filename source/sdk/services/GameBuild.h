#pragma once
#include <string>

namespace GameBuild {
	enum class PlatformKind {
		Unknown,
		Steam,
		Epic,
		Xbox,
	};

	PlatformKind Platform();
	const char* PlatformName();
	bool IsModifiedBuild();
	int Changelist();
	const std::string& PakKey();

	bool Hook();
}
