#include "TTHPlugins.h"

#include "sdk/patch/GamePatchManager.h"
#include "utils/prettyprint.h"
#include "Events.h"
#include "HookInfo.h"
#include "IniReader.h"
#include "StateFile.h"
#include <Windows.h>
#include <vector>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

namespace TTHPlugins {
	constexpr const char*	FOLDER			= "TTHPlugins";
	constexpr const char*	EXTENSION		= ".ttp";
	constexpr const char*	REGISTER_EXPORT	= "TTHRegister";
	constexpr const char*	VERSION_EXPORT	= "TTHSdkVersion";

	static std::vector<Plugin*> Plugins;
	static MK12TTH::SDK HostSdk = {};
	static TTHPatch PatchTable = {};
	static TTHEvents EventsTable = {};

	static Events::Id EventIds[] = {
		Events::Id::FrameTick,
		Events::Id::InputUpdate,
		Events::Id::InputPressed,
		Events::Id::FindText,
		Events::Id::MountSkip,
		Events::Id::ConfigLoaded,
		Events::Id::FightStart,
		Events::Id::NameSwap,
		Events::Id::MainMenuEntries,
		Events::Id::MainMenuBuilt,
	};

	void Transition(Plugin* plugin, State to, const std::string& reason)
	{
		bool allowed = false;
		if (plugin->current == State::Found)
			allowed = to == State::Registered || to == State::Off || to == State::Failed;
		else if (plugin->current == State::Registered)
			allowed = to == State::Failed || to == State::Skipped || to == State::Started;

		if (!allowed)
		{
			printfError("TTH plugin %s can't go from state %d to %d", plugin->szFile.c_str(), (int)plugin->current, (int)to);
			return;
		}

		plugin->current = to;
		plugin->szReason = reason;

		const char* name = plugin->szFile.c_str();
		if (!plugin->szName.empty())
			name = plugin->szName.c_str();

		switch (to)
		{
		case State::Started:
			printfSuccess("%s %s started", name, plugin->szVersion.c_str());
			break;
		case State::Off:
			printf("%s is off\n", name);
			break;
		case State::Failed:
			printfError("%s failed. %s", name, reason.c_str());
			break;
		case State::Skipped:
			printfWarning("%s skipped. %s", name, reason.c_str());
			break;
		default:
			break;
		}
	}

	std::string MakeId(const std::string& name)
	{
		std::string id = name;
		for (size_t i = 0; i < id.size(); i++)
		{
			if (id[i] == ' ')
				id[i] = '_';
			else
				id[i] = (char)tolower((unsigned char)id[i]);
		}

		return id;
	}

	bool IsAtLeast(const char* version, const char* minVersion)
	{
		while (*version || *minVersion)
		{
			char* nextVersion = (char*)version;
			char* nextMin = (char*)minVersion;
			long x = strtol(version, &nextVersion, 10);
			long y = strtol(minVersion, &nextMin, 10);
			if (x != y)
				return x > y;

			if (nextVersion == version && nextMin == minVersion)
				return true;

			version = nextVersion;
			minVersion = nextMin;
			if (*version == '.')
				version++;

			if (*minVersion == '.')
				minVersion++;
		}

		return true;
	}

	std::string FolderPath()
	{
		char moduleName[MAX_PATH] = {};
		GetModuleFileNameA((HINSTANCE)&__ImageBase, moduleName, MAX_PATH);

		std::string module = moduleName;
		return module.substr(0, module.find_last_of('\\') + 1) + FOLDER + "\\";
	}

	Plugin* FindPlugin(const std::string& id)
	{
		for (size_t i = 0; i < Plugins.size(); i++)
		{
			if (Plugins[i]->current != State::Found && !_stricmp(Plugins[i]->szId.c_str(), id.c_str()))
				return Plugins[i];
		}

		return nullptr;
	}

	void Scan()
	{
		WIN32_FIND_DATAA found = {};

		std::string pattern = FolderPath() + "*" + EXTENSION;

		HANDLE hFind = FindFirstFileA(pattern.c_str(), &found);
		if (hFind == INVALID_HANDLE_VALUE)
			return;

		do
		{
			Plugin* plugin = new Plugin();
			plugin->szFile = found.cFileName;
			plugin->current = State::Found;
			Plugins.push_back(plugin);

			for (size_t i = Plugins.size() - 1; i > 0 && _stricmp(Plugins[i - 1]->szFile.c_str(), Plugins[i]->szFile.c_str()) > 0; i--)
				std::swap(Plugins[i - 1], Plugins[i]);
		} while (FindNextFileA(hFind, &found));

		FindClose(hFind);
	}

	void Unload(Plugin* plugin, State to, const std::string& reason)
	{
		FreeLibrary(plugin->hModule);
		plugin->hModule = nullptr;
		plugin->Info = {};
		Transition(plugin, to, reason);
	}

	void Register(Plugin* plugin, CIniReader& stateIni)
	{
		std::string path = FolderPath() + plugin->szFile;
		plugin->hModule = LoadLibraryExA(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
		if (!plugin->hModule)
		{
			Transition(plugin, State::Failed, "Couldn't be loaded");
			return;
		}

		TTHSdkVersionType* sdkVersion = (TTHSdkVersionType*)GetProcAddress(plugin->hModule, VERSION_EXPORT);
		TTHRegisterType* registerPlugin = (TTHRegisterType*)GetProcAddress(plugin->hModule, REGISTER_EXPORT);
		if (!sdkVersion || !registerPlugin)
		{
			Unload(plugin, State::Failed, "It isn't a TTH plugin");
			return;
		}

		if (sdkVersion() > TTH_SDK_VERSION)
		{
			Unload(plugin, State::Failed, std::string("Needs a newer ") + HookInfo.szName);
			return;
		}

		plugin->Info = {};
		plugin->Sdk = HostSdk;
		if (!registerPlugin(&plugin->Sdk, &plugin->Info))
		{
			Unload(plugin, State::Failed, "Couldn't register");
			return;
		}

		if (plugin->Info.szName)
			plugin->szName = plugin->Info.szName;

		if (plugin->Info.szVersion)
			plugin->szVersion = plugin->Info.szVersion;

		if (plugin->Info.szAuthor)
			plugin->szAuthor = plugin->Info.szAuthor;

		if (plugin->Info.szId)
			plugin->szId = plugin->Info.szId;
		else if (!plugin->szName.empty())
			plugin->szId = MakeId(plugin->szName);
		else
			plugin->szId = MakeId(plugin->szFile.substr(0, plugin->szFile.find_last_of('.')));

		plugin->Sdk.szPluginId = plugin->szId.c_str();

		Plugin* other = FindPlugin(plugin->szId);
		if (other)
		{
			Unload(plugin, State::Failed, "It has the same id as " + other->szFile);
			return;
		}

		if (!stateIni.ReadBoolean((char*)StateFile::PLUGINS, (char*)plugin->szId.c_str(), true))
		{
			Unload(plugin, State::Off, "");
			return;
		}

		Transition(plugin, State::Registered, "");
	}

	bool TryStart(Plugin* plugin)
	{
		for (int32_t i = 0; i < plugin->Info.needCount; i++)
		{
			const TTHPluginNeed& need = plugin->Info.needs[i];
			if (!need.szId)
				continue;

			Plugin* needed = FindPlugin(need.szId);
			if (!needed)
			{
				Transition(plugin, State::Skipped, std::string("Needs ") + need.szId + " (not installed)");
				return true;
			}

			std::string name = needed->szName;
			if (name.empty())
				name = needed->szId;

			if (needed->current == State::Off)
			{
				Transition(plugin, State::Skipped, "Needs " + name + " (off)");
				return true;
			}

			if (need.szMinVersion && !IsAtLeast(needed->szVersion.c_str(), need.szMinVersion))
			{
				Transition(plugin, State::Skipped, "Needs " + name + " " + need.szMinVersion + " or newer");
				return true;
			}

			if (needed->current == State::Failed || needed->current == State::Skipped)
			{
				Transition(plugin, State::Skipped, "Needs " + name + " (not started)");
				return true;
			}

			if (needed->current != State::Started)
				return false;
		}

		const char* failure = nullptr;
		if (!plugin->Info.start || !plugin->Info.start(&failure))
		{
			GamePatcher->UndoOwner(plugin->szId.c_str());
			Events::RemoveAllHandlersFor(plugin->szId.c_str());

			std::string reason = "Couldn't start";
			if (failure)
				reason = failure;

			Transition(plugin, State::Failed, reason);
			return true;
		}

		Transition(plugin, State::Started, "");
		return true;
	}

	void Log(const char* text)
	{
		printf("%s\n", text);
	}

	const char* GetActivePluginId(const char* id)
	{
		Plugin* plugin = nullptr;
		if (id)
			plugin = FindPlugin(id);

		if (!plugin || plugin->current == State::Found || plugin->current == State::Off)
			return nullptr;

		if (plugin->current == State::Failed || plugin->current == State::Skipped)
			return nullptr;

		return plugin->szId.c_str();
	}

	// Patch

	uint64_t GameBase()
	{
		return GamePatcher->GetBaseAddr();
	}

	bool PatchCall(const char* plugin, uint64_t addr, void* proxy, void** original, bool jump, const char* name)
	{
		PatchTypeEnum type = PATCH_CALL;
		if (jump)
			type = PATCH_JUMP;

		const char* as = GetActivePluginId(plugin);
		if (as)
			return GamePatcher->ProxyCall(as, addr, proxy, original, type, name);

		return false;
	}

	bool PatchEntry(const char* plugin, uint64_t addr, void* proxy, void** original, const char* name)
	{
		const char* as = GetActivePluginId(plugin);
		if (as)
			return GamePatcher->ProxyEntry(as, addr, proxy, original, name);

		return false;
	}

	bool PatchReplace(const char* plugin, uint64_t addr, void* replacement, const char* name)
	{
		const char* as = GetActivePluginId(plugin);
		if (as)
			return GamePatcher->Replace(as, addr, replacement, name);

		return false;
	}

	bool PatchUnproxy(const char* plugin, uint64_t addr, const char* name)
	{
		const char* as = GetActivePluginId(plugin);
		if (as)
			return GamePatcher->Unproxy(as, addr, name);

		return false;
	}

	bool PatchCode(const char* plugin, uint64_t addr, const void* bytes, uint8_t len, const char* name)
	{
		const char* as = GetActivePluginId(plugin);
		if (as)
			return GamePatcher->WriteRecorded(as, addr, bytes, len, Patch::Kind::Code, name);

		return false;
	}

	bool PatchPointer(const char* plugin, uint64_t addr, void* ptr, const char* name)
	{
		const char* as = GetActivePluginId(plugin);
		if (!as)
			return false;

		uint8_t size = sizeof(ptr);
		return GamePatcher->WriteRecorded(as, addr, &ptr, size, Patch::Kind::Pointer, name);
	}

	bool PatchData(const char* plugin, uint64_t addr, const void* bytes, uint8_t len, const char* name)
	{
		const char* as = GetActivePluginId(plugin);
		if (as)
			return GamePatcher->WriteRecorded(as, addr, bytes, len, Patch::Kind::Data, name);

		return false;
	}

	int PatchUndo(const char* plugin)
	{
		const char* as = GetActivePluginId(plugin);
		if (as)
			return GamePatcher->UndoOwner(as);

		return 0;
	}

	// Events

	Events::Id* EventOf(TTHEvent which)
	{
		int index = (int)which;
		if (index < 0 || index >= _countof(EventIds))
			return nullptr;

		return &EventIds[index];
	}

	bool AddPluginHandler(const char* plugin, TTHEvent which, void* fn, void* context, int32_t priority)
	{
		const char* as = GetActivePluginId(plugin);
		Events::Id* event = EventOf(which);
		if (as && event)
			return Events::AddHandlerFor(as, *event, fn, context, priority);

		return false;
	}

	bool RemovePluginHandler(const char* plugin, TTHEvent which, void* fn, void* context)
	{
		const char* as = GetActivePluginId(plugin);
		Events::Id* event = EventOf(which);
		if (as && event)
			return Events::RemoveHandlerFor(as, *event, fn, context);

		return false;
	}

	void LoadAll(const TTHMenu* menu)
	{
		PatchTable.GameBase = GameBase;
		PatchTable.ProxyCall = PatchCall;
		PatchTable.ProxyEntry = PatchEntry;
		PatchTable.Replace = PatchReplace;
		PatchTable.Unproxy = PatchUnproxy;
		PatchTable.WriteCode = PatchCode;
		PatchTable.WritePointer = PatchPointer;
		PatchTable.WriteData = PatchData;
		PatchTable.Undo = PatchUndo;

		EventsTable.Add = AddPluginHandler;
		EventsTable.Remove = RemovePluginHandler;

		HostSdk.version = TTH_SDK_VERSION;
		HostSdk.szHostName = HookInfo.szName;
		HostSdk.szHostVersion = HookInfo.szVersion;
		HostSdk.Log = Log;
		HostSdk.Menu = menu;
		HostSdk.Patch = &PatchTable;
		HostSdk.Events = &EventsTable;

		Scan();

		CIniReader stateIni((char*)StateFile::FileName());
		for (size_t i = 0; i < Plugins.size(); i++)
			Register(Plugins[i], stateIni);

		bool progress = true;
		while (progress)
		{
			progress = false;
			for (size_t i = 0; i < Plugins.size(); i++)
			{
				if (Plugins[i]->current == State::Registered && TryStart(Plugins[i]))
					progress = true;
			}
		}

		for (size_t i = 0; i < Plugins.size(); i++)
		{
			if (Plugins[i]->current == State::Registered)
				Transition(Plugins[i], State::Skipped, "Its plugins need each other");
		}
	}

	int Count()
	{
		return (int)Plugins.size();
	}

	const Plugin* Get(int index)
	{
		if (index < 0 || index >= Count())
			return nullptr;

		return Plugins[index];
	}
}
