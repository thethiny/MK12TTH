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
	typedef void (OnSwitchType)(bool isActive);

	struct FeatureMode {
		const wchar_t*	szLabel;
		const char*		szIniValue;
	};

	struct FeatureDefinition {
		Id							which;
		const char*					szIniKey;
		bool						bIniDefault;
		Kind						type;
		std::vector<Id>				needs;
		InstallType*				install;
		const wchar_t*				szTitle;
		const wchar_t*				szDescription;
		bool						bLiveDefault = true;
		const char*					szIniSection = "Patches";
		OnSwitchType*				onSwitch = nullptr;
		std::vector<FeatureMode>	modes;
	};

	void DefineAll();

	void Define(const FeatureDefinition& feature);
	void InstallAll();

	const FeatureDefinition* Get(Id which);
	State GetState(Id which);
	Id BlockedBy(Id which);
	bool IsInstalled(Id which);
	bool IsActive(Id which);
	void SetActive(Id which, bool isActive);

	bool HasStartupSwitch(Id which);
	int StartupMode(Id which);

	std::wstring Explain(Id which);
	void PrintSummary();
}
