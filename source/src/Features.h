#pragma once
#include <string>
#include <vector>

namespace Features {
	enum class Id {
		VersionInfo,
		ModLoader,
		GameState,
		Popups,
		ModSettings,
		PakMods,
		EngineConfig,
		NameTable,
		StringSwap,
		Announcer,
		FightMetadata,
		FightMetadataLog,
		FloydTracking,
		FloydTowerAlert,
		ProfileGetter,
		Curl,
		PrivateServer,
		AttractMode,
		KeepRunning,
		FastBoot,
		FloydFight,
		Count
	};

	enum class State {
		Pending,
		Disabled,
		Installed,
		Failed,
		Blocked,
	};

	enum class Kind {
		Hidden,
		Startup,
		Live,
	};

	typedef bool (InstallType)();
	typedef void (OnSwitchType)(bool bActive);

	struct Mode {
		const wchar_t*	Label;
		const char*		IniValue;
	};

	struct Definition {
		Id					Which;
		const char*			IniKey;
		bool				bIniDefault;
		Kind				Type;
		std::vector<Id>		Needs;
		InstallType*		Install;
		const wchar_t*		Title;
		const wchar_t*		Description;
		bool				bLiveDefault = true;
		const char*			IniSection = "Patches";
		OnSwitchType*		OnSwitch = nullptr;
		std::vector<Mode>	Modes;
	};

	void DefineAll();

	void Define(const Definition& Feature);
	void InstallAll();

	const Definition& Get(Id Which);
	State GetState(Id Which);
	Id BlockedBy(Id Which);
	bool IsInstalled(Id Which);
	bool IsActive(Id Which);
	void SetActive(Id Which, bool bActive);

	bool HasStartupSwitch(Id Which);
	int StartupMode(Id Which);

	std::wstring Explain(Id Which);
	void PrintSummary();
}
