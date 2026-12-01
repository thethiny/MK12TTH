#pragma once

namespace StateFile {
	const char* FileName();
	constexpr const char* MODS			= "Mods";
	constexpr const char* LIVE			= "Live";
	constexpr const char* FIRST_RUN		= "FirstRun";

	void Migrate(); // Migrate cache to serialized format
}
