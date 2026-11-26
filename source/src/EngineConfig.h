#pragma once
#include "PakMods.h"
#include <string>
#include <vector>

namespace EngineConfig {
	struct Value {
		std::wstring	Section;
		std::wstring	Key;
		std::wstring	Text;
	};

	struct LooseFile {
		std::wstring		ModFolder;
		std::wstring		Path;
		std::vector<Value>	Values;
	};

	void Scan();
	std::vector<const LooseFile*> FilesFor(const PakMods::Mod& mod);

	// Found by the hooks
	struct GameFunctions {
		void**	Config;
		void*	EngineIniName;
		void*	SetString;
		void*	GetString;
		void*	FindFile;
	};
	void SetGameFunctions(const GameFunctions& Functions);
	void Inject();
}
