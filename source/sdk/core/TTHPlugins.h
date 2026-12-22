#pragma once
#include "TTHSDK.h"
#include <Windows.h>
#include <string>

namespace TTHPlugins {
	enum class State {
		Found,
		Registered,
		Off,
		Failed,
		Skipped,
		Started,
	};

	struct Plugin {
		std::string		szFile;
		std::string		szId;
		std::string		szName;
		std::string		szVersion;
		std::string		szAuthor;
		std::string		szReason;
		HMODULE			hModule;
		TTHPluginInfo	Info;
		MK12TTH::SDK	Sdk;
		State			current;
	};

	void LoadAll(const TTHMenu* menu);
	int Count();
	const Plugin* Get(int index);
}
