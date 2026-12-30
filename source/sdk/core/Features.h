#pragma once
#include <string>
#include <vector>

namespace Features {
	enum class Id {
		GameBuild,
		VersionInfo,
		ModLoader,
		GameState,
		Popups,
		PakMods,
		EngineConfig,
		NameTable,
		StringSwap,
		Announcer,
		ProfileGetter,
		Curl,
		PrivateServer,
		AttractMode,
		KeepRunning,
		FastBoot,
		FightLayout,
		Mappings,
		AppFirst,
		Max = 64
	};

	enum class State {
		Pending,
		Disabled,
		Hooked,
		Failed,
		Blocked,
	};

	enum class Kind {
		Hidden,
		Startup,
		Live,
	};

	typedef bool (HookType)();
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
		HookType*					hook;
		const wchar_t*				szTitle;
		const wchar_t*				szDescription;
		bool						bLiveDefault = true;
		const char*					szIniSection = "Patches";
		OnSwitchType*				onSwitch = nullptr;
		std::vector<FeatureMode>	modes;
		HookType*					ready = nullptr;	// After the plugins loaded, for the work that needs what they added
	};

	void RegisterAll();

	void Register(const FeatureDefinition& feature);
	void BeginSetup(); // Until PrintSummary: the log file only at the default log level
	void HookAll();
	void ReadyAll();

	const FeatureDefinition* Get(Id which);
	State GetState(Id which);
	Id BlockedBy(Id which);
	bool IsHooked(Id which);
	bool IsActive(Id which);
	bool IsKeyActive(const char* key);
	const wchar_t* KeyTitle(const char* key);
	void SetActive(Id which, bool isActive);

	bool HasStartupSwitch(Id which);
	int StartupMode(Id which);

	std::wstring Explain(Id which);
	void PrintSummary();

	void ShowInOrder(const Id* order, int count);
	int ShownCount();
	Id ShownAt(int index);
}
