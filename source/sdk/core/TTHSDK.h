#pragma once
#include <cstdint>
#include "ModId.h"

#define TTH_SDK_VERSION		4

enum class TTHEvent : int32_t {
	FrameTick,
	InputUpdate,
	InputPressed,
	GameText,
	MountSkip,
	ConfigLoaded,
	FightStart,
	NameSwap,
	MainMenuEntries,
	MainMenuBuilt,
};

struct TTHPatch {
	uint64_t	(*GameBase)();
	bool		(*ProxyCall)(const char* plugin, uint64_t address, void* proxy, void** original, bool jump, const char* name);
	bool		(*ProxyEntry)(const char* plugin, uint64_t address, void* proxy, void** original, const char* name);
	bool		(*Replace)(const char* plugin, uint64_t address, void* replacement, const char* name);
	bool		(*Unproxy)(const char* plugin, uint64_t address, const char* name);
	bool		(*WriteCode)(const char* plugin, uint64_t address, const void* bytes, uint8_t size, const char* name);
	bool		(*WritePointer)(const char* plugin, uint64_t address, void* value, const char* name);
	bool		(*WriteData)(const char* plugin, uint64_t address, const void* bytes, uint8_t size, const char* name);
	int			(*Undo)(const char* plugin);
};

struct TTHEvents {
	bool	(*Add)(const char* plugin, TTHEvent which, void* function, void* context, int32_t priority);
	bool	(*Remove)(const char* plugin, TTHEvent which, void* function, void* context);
};

struct TTHMenuChoice {
	const wchar_t*	szLabel;
	const char*		szIniValue;
	const wchar_t*	szDescription;
};

typedef void			(TTHActionType)();
typedef void			(TTHLogType)(const char* text);
typedef int32_t			(TTHChoiceGetType)();
typedef void			(TTHChoiceSetType)(int32_t value);
typedef const wchar_t*	(TTHTextType)();

struct TTHMenu {
	void*	(*AddModsTab)(const wchar_t* title);
	void*	(*AddSettingsTab)(const wchar_t* title);
	void*	(*AddPage)(void* tab, const wchar_t* title, const wchar_t* description);
	void	(*AddCategory)(void* page, const wchar_t* title);
	void	(*AddFlag)(void* page, const wchar_t* title, const wchar_t* description, bool* flag);
	void	(*AddAction)(void* page, const wchar_t* title, const wchar_t* description, TTHActionType* action);
	void	(*AddSetting)(void* page, const wchar_t* title, const wchar_t* description, const char* iniFile, const char* section,
		const char* key, const TTHMenuChoice* choices, int32_t choiceCount, int32_t defaultValue);
	void	(*AddChoice)(void* page, const wchar_t* title, const wchar_t* description, const TTHMenuChoice* choices, int32_t choiceCount,
		TTHChoiceGetType* get, TTHChoiceSetType* set);
	void	(*AddInfo)(void* page, const wchar_t* title, const wchar_t* description, TTHTextType* value);
};

struct TTHListener {
	void*			function;
	void*			context;
	const char*		szPlugin;
};

struct TTHHooks {
	bool	(*Place)(const char* plugin, const char* hook, uint64_t address, void* proxy, void** original);
	bool	(*Listen)(const char* plugin, const char* hook, void* function, void* context); // Needs a need on the placing plugin
	int32_t	(*ListenerCount)(const char* plugin, const char* hook);
	bool	(*GetListener)(const char* plugin, const char* hook, int32_t index, TTHListener* out);
};

// Mods in the plugin's own folder: Win64\TTHPlugins\<plugin id>\<folder>, Content when folder is null.
// Each folder in it is one mod, like in Content\Mods. Only while the plugin starts
// Similar style to bepinex
struct TTHContent {
	bool	(*AddFolder)(const char* plugin, const char* folder);
};

struct TTHMainMenu {
	bool	(*AddEntry)(const char* plugin, const wchar_t* title, const wchar_t* description, TTHActionType* onPick);
};

typedef bool	(TTHHasType)(const char* id);

namespace MK12TTH {
	struct SDK {
		uint32_t			version;
		const char*			szHostName;
		const char*			szHostVersion;
		const char*			szPluginId;
		TTHLogType*			Log;
		const TTHMenu*		Menu;
		const TTHPatch*		Patch;
		const TTHEvents*	Events;
		TTHHasType*			Has;
		const TTHHooks*		Hooks;
		const TTHContent*	Content;	// SDK 3
		const TTHMainMenu*	MainMenu;	// SDK 4
	};
}

enum class TTHNeedKind : int32_t {
	Plugin,
	Feature,
};

struct TTHPluginNeed {
	const char*		szId;
	const char*		szMinVersion;
	TTHNeedKind		kind;
	bool			optional;
};

typedef bool	(TTHStartType)(const char** failure);

struct TTHPluginInfo {
	const char*				szId;
	const char*				szName;
	const char*				szVersion;
	const char*				szAuthor;
	const TTHPluginNeed*	needs;
	int32_t					needCount;
	TTHStartType*			start;
	const char*				szPackage;
};

typedef bool	(TTHRegisterType)(const MK12TTH::SDK* sdk, TTHPluginInfo* info);
typedef uint32_t	(TTHSdkVersionType)();

#ifdef TTH_PLUGIN
extern "C" __declspec(dllexport) inline uint32_t TTHSdkVersion()
{
	return TTH_SDK_VERSION;
}
#endif
