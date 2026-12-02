#pragma once
#include <string>
#include <unordered_map>

namespace WebCapture {
	bool Hook();
}

namespace HookMetadata {
	typedef std::unordered_map<std::string, bool> ActiveMods;

	extern ActiveMods			ActiveModsMap;

	bool HasResponseCapture();
}
