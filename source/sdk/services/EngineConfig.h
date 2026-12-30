#pragma once
#include "PakMods.h"
#include <string>
#include <vector>

namespace EngineConfig {
	struct EngineIniValue {
		std::wstring	szSection;
		std::wstring	szKey;
		std::wstring	szText;
	};

	struct LooseFile {
		std::wstring				szModFolder;
		std::string					szModKey;	// Its mod's state key
		std::wstring				szPath;
		std::vector<EngineIniValue>	values;
	};

	void Scan();
	std::vector<const LooseFile*> FilesFor(const PakMods::PakMod& pakMod);

	// Found by the hooks
	struct GameFunctions {
		void**	lpConfig;
		void*	lpEngineIniName;
		void*	lpSetString;
		void*	lpGetString;
		void*	lpFindFile;
	};
	void SetGameFunctions(const GameFunctions& functions);
	void Inject();
	bool Hook();
	bool Ready();
}
