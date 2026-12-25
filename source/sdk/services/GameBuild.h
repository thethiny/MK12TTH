#pragma once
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

	bool Hook();
}
