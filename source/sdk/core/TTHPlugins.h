#pragma once
#include "TTHSDK.h"
#include <Windows.h>
#include <string>
#include <vector>

namespace TTHPlugins {
	enum class State {
		Found,
		Registered,
		Off,
		Failed,
		Skipped,
		Started,
		Duplicate,		// Already loaded
		DuplicateMismatch,	// Already loaded but clashes with another version
	};

	enum class NeedState {
		Ready,
		NotInstalled,
		Off,
		TooOld,
		Failed,
		NotStarted,
		FeatureOff,
		NoFeature,
	};

	struct Plugin {
		std::string					szFile;
		std::string					szId;
		std::string					szName;
		std::string					szVersion;
		std::string					szAuthor;
		std::string					szPackage;
		std::string					szReason;
		std::vector<std::string>	notes;
		std::vector<TTHPluginNeed>	needs;
		HMODULE						hModule;
		TTHPluginInfo				Info;
		MK12TTH::SDK				Sdk;
		uint32_t					sdkVersion;
		Plugin*						Original;
		State						current;
	};

	typedef bool			(FeatureOnType)(const char* key);
	typedef const wchar_t*	(FeatureTitleType)(const char* key);

	// Features answers these and PluginTest passes its own
	struct FeatureLookup {
		FeatureOnType*		IsOn;
		FeatureTitleType*	Title;
	};

	typedef bool			(ContentFolderType)(const wchar_t* path, const wchar_t* name);
	typedef bool			(MainMenuEntryType)(const char* plugin, const wchar_t* title, const wchar_t* description, TTHActionType* onPick);

	struct HostServices {
		ContentFolderType*	AddFolder;
		MainMenuEntryType*	AddMainMenuEntry;
	};

	void LoadAll(const TTHMenu* menu, const FeatureLookup* features, const HostServices* host); // ContentFolderType* addFolder);
	int Count();
	const Plugin* Get(int index);
	std::string DisplayName(const Plugin* plugin);
	bool HasSwitch(const Plugin* plugin);
	std::vector<std::string> Packages();
	NeedState GetNeedState(const Plugin* plugin, size_t index);
	std::string NeedText(const Plugin* plugin, size_t index);
	std::vector<std::string> Conflicts(const Plugin* plugin);
}
