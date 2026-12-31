#include "TTHPlugins.h"

#include "sdk/patch/GamePatchManager.h"
#include "utils/prettyprint.h"
#include "utils/TextUtils.h"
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
	constexpr const char*	CONTENT_FOLDER	= "Content";

	struct NeedV1 {
		const char*		szId;
		const char*		szMinVersion;
	};

	enum class HookState {
		Placed,
		Failed,
		Undone,
	};

	struct HookListener {
		Plugin*		Owner;
		void*		function;
		void*		context;
	};

	struct SharedHook {
		std::string					szId;
		uint64_t					address;
		Plugin*						Owner;
		HookState					current;
		std::vector<HookListener>	listeners;
	};

	struct PatchConflict {
		uint64_t		address;
		Plugin*			Owner;
		std::string		szName;
		Plugin*			Other;			// Null when the other patch is the host's
		std::string		szOtherOwner;
		std::string		szOtherName;
	};

	static std::vector<Plugin*> Plugins;
	static std::vector<SharedHook> SharedHooks;
	static std::vector<PatchConflict> PatchConflicts;
	static MK12TTH::SDK HostSdk = {};
	static TTHPatch PatchTable = {};
	static TTHEvents EventsTable = {};
	static TTHHooks HooksTable = {};
	static TTHContent ContentTable = {};
	static TTHMainMenu MainMenuTable = {};
	static FeatureLookup FeatureTable = {};
	// static ContentFolderType* ContentHost = nullptr;
	static HostServices Host = {};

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

	std::string DisplayName(const Plugin* plugin)
	{
		if (!plugin->szName.empty())
			return plugin->szName;

		if (!plugin->szId.empty())
			return plugin->szId;

		return plugin->szFile;
	}

	void Transition(Plugin* plugin, State to, const std::string& reason)
	{
		bool allowed = false;
		if (plugin->current == State::Found)
			allowed = to == State::Registered || to == State::Off || to == State::Failed || to == State::Duplicate || to == State::DuplicateMismatch;
		else if (plugin->current == State::Registered)
			allowed = to == State::Failed || to == State::Skipped || to == State::Started;

		if (!allowed)
		{
			printfError("TTH plugin %s can't go from state %d to %d", plugin->szFile.c_str(), (int)plugin->current, (int)to);
			return;
		}

		plugin->current = to;
		plugin->szReason = reason;

		/*const char* name = plugin->szFile.c_str();
		if (!plugin->szName.empty())
			name = plugin->szName.c_str();*/
		std::string name = DisplayName(plugin);

		switch (to)
		{
		case State::Started:
			printfSuccess("%s %s started", name.c_str(), plugin->szVersion.c_str());
			break;
		case State::Off:
			printf("%s is off\n", name.c_str());
			break;
		case State::Failed:
		case State::DuplicateMismatch:
			printfError("%s failed. %s", name.c_str(), reason.c_str());
			break;
		case State::Skipped:
		case State::Duplicate:
			printfWarning("%s skipped. %s", name.c_str(), reason.c_str());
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

	bool IsCopy(const Plugin* plugin)
	{
		return plugin->current == State::Duplicate || plugin->current == State::DuplicateMismatch;
	}

	Plugin* FindPlugin(const std::string& id)
	{
		for (size_t i = 0; i < Plugins.size(); i++)
		{
			if (Plugins[i]->current != State::Found && !IsCopy(Plugins[i]) && !_stricmp(Plugins[i]->szId.c_str(), id.c_str()))
				return Plugins[i];
		}

		return nullptr;
	}

	std::string PluginSource(const Plugin* plugin)
	{
		if (!plugin->szPackage.empty())
			return plugin->szPackage;

		return plugin->szFile;
	}

	bool SamePackage(const Plugin* plugin, const Plugin* other)
	{
		return other && !plugin->szPackage.empty() && plugin->szPackage == other->szPackage;
	}

	bool IsFeatureOn(const char* key)
	{
		return FeatureTable.IsOn && FeatureTable.IsOn(key);
	}

	const wchar_t* FeatureTitle(const char* key)
	{
		if (!FeatureTable.Title)
			return nullptr;

		return FeatureTable.Title(key);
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
		plugin->needs.clear();
		Transition(plugin, to, reason);
	}

	void CopyNeeds(Plugin* plugin)
	{
		plugin->needs.clear();

		if (!plugin->Info.needs)
			return;

		for (int32_t i = 0; i < plugin->Info.needCount; i++)
		{
			TTHPluginNeed need = {};
			if (plugin->sdkVersion < 2)
			{
				const NeedV1* oldNeeds = (const NeedV1*)plugin->Info.needs;
				need.szId = oldNeeds[i].szId;
				need.szMinVersion = oldNeeds[i].szMinVersion;
			}
			else
				need = plugin->Info.needs[i];

			if (need.szId)
				plugin->needs.push_back(need);
		}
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

		plugin->sdkVersion = sdkVersion();
		if (plugin->sdkVersion > TTH_SDK_VERSION)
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

		if (plugin->Info.szPackage)
			plugin->szPackage = plugin->Info.szPackage;

		if (plugin->Info.szId)
			plugin->szId = plugin->Info.szId;
		else if (!plugin->szName.empty())
			plugin->szId = MakeId(plugin->szName);
		else
			plugin->szId = MakeId(plugin->szFile.substr(0, plugin->szFile.find_last_of('.')));

		plugin->Sdk.szPluginId = plugin->szId.c_str();
		CopyNeeds(plugin);

		/*Plugin* other = FindPlugin(plugin->szId);
		if (other)
		{
			Unload(plugin, State::Failed, "It has the same id as " + other->szFile);
			return;
		}*/
		Plugin* loaded = FindPlugin(plugin->szId);
		if (loaded)
		{
			plugin->Original = loaded;

			std::string name = DisplayName(loaded);
			if (plugin->szVersion == loaded->szVersion)
				Unload(plugin, State::Duplicate, name + " is already loaded from " + PluginSource(loaded) + " (duplicate skipped)");
			else
				Unload(plugin, State::DuplicateMismatch, name + " " + loaded->szVersion + " is already loaded from " + PluginSource(loaded) + "; this copy is " + plugin->szVersion);

			return;
		}

		if (!stateIni.ReadBoolean((char*)StateFile::PLUGINS, (char*)plugin->szId.c_str(), true))
		{
			Unload(plugin, State::Off, "");
			return;
		}

		Transition(plugin, State::Registered, "");
	}

	// Needs

	Plugin* NeededPlugin(const TTHPluginNeed& need)
	{
		if (need.kind != TTHNeedKind::Plugin || !need.szId)
			return nullptr;

		return FindPlugin(need.szId);
	}

	std::string NeedName(const TTHPluginNeed& need)
	{
		const wchar_t* title = nullptr;
		if (need.kind == TTHNeedKind::Feature)
			title = FeatureTitle(need.szId);

		if (title)
			return Narrow(title);

		Plugin* needed = NeededPlugin(need);
		if (needed)
			return DisplayName(needed);

		return need.szId;
	}

	std::string NeedLabel(const TTHPluginNeed& need)
	{
		std::string label = NeedName(need);
		if (need.kind == TTHNeedKind::Plugin && need.szMinVersion)
			label += std::string(" ") + need.szMinVersion + " or newer";

		return label;
	}

	NeedState StateOfNeed(const TTHPluginNeed& need)
	{
		if (need.kind == TTHNeedKind::Feature)
		{
			if (!FeatureTitle(need.szId))
				return NeedState::NoFeature;

			if (!IsFeatureOn(need.szId))
				return NeedState::FeatureOff;

			return NeedState::Ready;
		}

		Plugin* needed = NeededPlugin(need);
		if (!needed)
			return NeedState::NotInstalled;

		if (needed->current == State::Off)
			return NeedState::Off;

		if (need.szMinVersion && !IsAtLeast(needed->szVersion.c_str(), need.szMinVersion))
			return NeedState::TooOld;

		if (needed->current == State::Failed)
			return NeedState::Failed;

		if (needed->current != State::Started)
			return NeedState::NotStarted;

		return NeedState::Ready;
	}

	// TODO: Prepare a localization file cuz this is getting out of hand, and make sure the file is not shipped it's just macrod or sth
	std::string NeedStateText(NeedState state)
	{
		switch (state)
		{
		case NeedState::Ready:
			return "ready";
		case NeedState::NotInstalled:
			return "not installed";
		case NeedState::Off:
			return "off";
		case NeedState::TooOld:
			return "too old";
		case NeedState::Failed:
			return "failed";
		case NeedState::NotStarted:
			return "not started";
		case NeedState::FeatureOff:
			return std::string("off in ") + HookInfo.szName;
		case NeedState::NoFeature:
			return std::string("not in ") + HookInfo.szName;
		}

		return "";
	}

	// Start Order

	bool IsPlain(const Plugin* plugin)
	{
		return plugin->szPackage.empty() && plugin->needs.empty();
	}

	bool Contains(const std::vector<Plugin*>& list, const Plugin* plugin)
	{
		for (size_t i = 0; i < list.size(); i++)
		{
			if (list[i] == plugin)
				return true;
		}

		return false;
	}

	bool Waits(const Plugin* plugin, const std::vector<Plugin*>& waiting)
	{
		for (size_t i = 0; i < plugin->needs.size(); i++)
		{
			if (Contains(waiting, NeededPlugin(plugin->needs[i])))
				return true;
		}

		return false;
	}

	bool Reaches(Plugin* from, const Plugin* to, const std::vector<Plugin*>& waiting)
	{
		std::vector<Plugin*> next = { from };
		std::vector<Plugin*> seen;

		while (!next.empty())
		{
			Plugin* plugin = next.back();
			next.pop_back();

			for (size_t i = 0; i < plugin->needs.size(); i++)
			{
				Plugin* needed = NeededPlugin(plugin->needs[i]);
				if (!Contains(waiting, needed))
					continue;

				if (needed == to)
					return true;

				if (Contains(seen, needed))
					continue;

				seen.push_back(needed);
				next.push_back(needed);
			}
		}

		return false;
	}

	int FailLoops(std::vector<Plugin*>& waiting)
	{
		std::vector<Plugin*> looped;
		for (size_t i = 0; i < waiting.size(); i++)
		{
			if (Reaches(waiting[i], waiting[i], waiting))
				looped.push_back(waiting[i]);
		}

		std::vector<std::string> reasons;
		for (size_t i = 0; i < looped.size(); i++)
		{
			std::vector<std::string> names;
			for (size_t j = 0; j < looped.size(); j++)
			{
				if (i == j || (Reaches(looped[i], looped[j], waiting) && Reaches(looped[j], looped[i], waiting)))
					names.push_back(DisplayName(looped[j]));
			}

			reasons.push_back(JoinNames(names) + " need each other");
		}

		for (size_t i = 0; i < looped.size(); i++)
		{
			Transition(looped[i], State::Failed, reasons[i]);

			for (size_t j = 0; j < waiting.size(); j++)
			{
				if (waiting[j] == looped[i])
				{
					waiting.erase(waiting.begin() + j);
					break;
				}
			}
		}

		return (int)looped.size();
	}

	std::vector<Plugin*> StartOrder()
	{
		std::vector<Plugin*> order;
		std::vector<Plugin*> waiting;

		for (size_t i = 0; i < Plugins.size(); i++)
		{
			if (Plugins[i]->current == State::Registered)
				waiting.push_back(Plugins[i]);
		}

		while (!waiting.empty())
		{
			int next = -1;
			for (size_t i = 0; i < waiting.size(); i++)
			{
				if (Waits(waiting[i], waiting))
					continue;

				if (next < 0 || (IsPlain(waiting[next]) && !IsPlain(waiting[i])))
					next = (int)i;
			}

			if (next >= 0)
			{
				order.push_back(waiting[next]);
				waiting.erase(waiting.begin() + next);
			}
			else if (!FailLoops(waiting))
				break;
		}

		return order;
	}

	// Shared Hooks

	std::string HookGoneText(const SharedHook& hook)
	{
		std::string text = DisplayName(hook.Owner) + " removed " + hook.szId;
		if (hook.current == HookState::Failed)
			text += " (failed)";

		return text;
	}

	void EndHook(SharedHook& hook, HookState to)
	{
		hook.current = to;
		for (size_t i = 0; i < hook.listeners.size(); i++)
			hook.listeners[i].Owner->notes.push_back(HookGoneText(hook));
	}

	void EndHooks(const Plugin* owner, uint64_t address, HookState to)
	{
		for (size_t i = 0; i < SharedHooks.size(); i++)
		{
			SharedHook& hook = SharedHooks[i];
			bool atAddress = !address || hook.address == address;
			if (hook.Owner == owner && hook.current == HookState::Placed && atAddress)
				EndHook(hook, to);
		}
	}

	void DropOwnListeners(const Plugin* owner)
	{
		for (size_t i = 0; i < SharedHooks.size(); i++)
		{
			std::vector<HookListener>& listeners = SharedHooks[i].listeners;
			for (size_t j = listeners.size(); j > 0; j--)
			{
				if (listeners[j - 1].Owner == owner)
					listeners.erase(listeners.begin() + (j - 1));
			}
		}
	}

	// The latest hook with this id in the plugin's package
	SharedHook* FindPackageHook(const Plugin* plugin, const char* hook)
	{
		for (size_t i = SharedHooks.size(); i > 0; i--)
		{
			if (SharedHooks[i - 1].szId == hook && SamePackage(plugin, SharedHooks[i - 1].Owner))
				return &SharedHooks[i - 1];
		}

		return nullptr;
	}

	/*bool TryStart(Plugin* plugin)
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
	}*/
	void TryStart(Plugin* plugin)
	{
		for (size_t i = 0; i < plugin->needs.size(); i++)
		{
			const TTHPluginNeed& need = plugin->needs[i];

			NeedState state = StateOfNeed(need);
			if (state == NeedState::Ready)
				continue;

			std::string problem = NeedLabel(need) + " (" + NeedStateText(state) + ")";
			if (!need.optional)
			{
				Transition(plugin, State::Skipped, "Needs " + problem);
				return;
			}

			plugin->notes.push_back("Runs without " + problem);
		}

		const char* failure = nullptr;
		if (!plugin->Info.start || !plugin->Info.start(&failure))
		{
			GamePatcher->UndoOwner(plugin->szId.c_str());
			Events::RemoveAllHandlersFor(plugin->szId.c_str());
			DropOwnListeners(plugin);
			EndHooks(plugin, 0, HookState::Failed);

			std::string reason = "Couldn't start";
			if (failure)
				reason = failure;

			Transition(plugin, State::Failed, reason);
			return;
		}

		Transition(plugin, State::Started, "");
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

	Plugin* ActivePlugin(const char* id)
	{
		const char* active = GetActivePluginId(id);
		if (!active)
			return nullptr;

		return FindPlugin(active);
	}

	bool HasNeed(const char* id)
	{
		if (!id)
			return false;

		Plugin* plugin = FindPlugin(id);
		if (plugin && plugin->current == State::Started)
			return true;

		return IsFeatureOn(id);
	}

	// Patch

	bool IsHook(Patch::Kind kind)
	{
		return kind == Patch::Kind::CallSite || kind == Patch::Kind::Replace || kind == Patch::Kind::EntryHook;
	}

	const char* PatchName(const char* name)
	{
		if (!name)
			return "patch";

		return name;
	}

	void AddConflict(Plugin* owner, uint64_t address, const char* name, const Patch::Record& other)
	{
		PatchConflict conflict = {};
		conflict.address = address;
		conflict.Owner = owner;
		conflict.szName = PatchName(name);
		conflict.Other = FindPlugin(other.szOwner);
		conflict.szOtherOwner = other.szOwner;
		conflict.szOtherName = PatchName(other.szName);
		PatchConflicts.push_back(conflict);
	}

	// GamePatcher still refuses overlaps after this
	bool AllowPatch(const char* owner, uint64_t address, uint8_t size, Patch::Kind kind, const char* name)
	{
		Plugin* plugin = FindPlugin(owner);

		Patch::Record other = {};
		for (size_t i = 0; GamePatcher->GetPatch(i, other); i++)
		{
			if (other.state != Patch::State::Applied || other.kind == Patch::Kind::Transient || !strcmp(other.szOwner, owner))
				continue;

			if (address >= other.address + other.size || other.address >= address + size)
				continue;

			if (!SamePackage(plugin, FindPlugin(other.szOwner)))
				AddConflict(plugin, address, name, other);
			else if (IsHook(kind) && IsHook(other.kind))
			{
				printfError("Can't hook %s at %p, %s of the same package is already there, listen to it instead", PatchName(name), (void*)address, PatchName(other.szName));
				return false;
			}
		}

		return true;
	}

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
		if (as && AllowPatch(as, addr, 5, Patch::Kind::CallSite, name))
			return GamePatcher->ProxyCall(as, addr, proxy, original, type, name);

		return false;
	}

	bool PatchEntry(const char* plugin, uint64_t addr, void* proxy, void** original, const char* name)
	{
		const char* as = GetActivePluginId(plugin);
		if (as && AllowPatch(as, addr, 5, Patch::Kind::EntryHook, name))
			return GamePatcher->ProxyEntry(as, addr, proxy, original, name);

		return false;
	}

	bool PatchReplace(const char* plugin, uint64_t addr, void* replacement, const char* name)
	{
		const char* as = GetActivePluginId(plugin);
		if (as && AllowPatch(as, addr, 5, Patch::Kind::Replace, name))
			return GamePatcher->Replace(as, addr, replacement, name);

		return false;
	}

	bool PatchUnproxy(const char* plugin, uint64_t addr, const char* name)
	{
		/*const char* as = GetActivePluginId(plugin);
		if (as)
			return GamePatcher->Unproxy(as, addr, name);

		return false;*/
		Plugin* as = ActivePlugin(plugin);
		if (!as || !GamePatcher->Unproxy(as->szId.c_str(), addr, name))
			return false;

		EndHooks(as, addr, HookState::Undone);
		return true;
	}

	bool PatchCode(const char* plugin, uint64_t addr, const void* bytes, uint8_t len, const char* name)
	{
		const char* as = GetActivePluginId(plugin);
		if (as && AllowPatch(as, addr, len, Patch::Kind::Code, name))
			return GamePatcher->WriteRecorded(as, addr, bytes, len, Patch::Kind::Code, name);

		return false;
	}

	bool PatchPointer(const char* plugin, uint64_t addr, void* ptr, const char* name)
	{
		const char* as = GetActivePluginId(plugin);
		if (!as)
			return false;

		uint8_t size = sizeof(ptr);
		if (!AllowPatch(as, addr, size, Patch::Kind::Pointer, name))
			return false;

		return GamePatcher->WriteRecorded(as, addr, &ptr, size, Patch::Kind::Pointer, name);
	}

	bool PatchData(const char* plugin, uint64_t addr, const void* bytes, uint8_t len, const char* name)
	{
		const char* as = GetActivePluginId(plugin);
		if (as && AllowPatch(as, addr, len, Patch::Kind::Data, name))
			return GamePatcher->WriteRecorded(as, addr, bytes, len, Patch::Kind::Data, name);

		return false;
	}

	int PatchUndo(const char* plugin)
	{
		/*const char* as = GetActivePluginId(plugin);
		if (as)
			return GamePatcher->UndoOwner(as);

		return 0;*/
		Plugin* as = ActivePlugin(plugin);
		if (!as)
			return 0;

		int undone = GamePatcher->UndoOwner(as->szId.c_str());
		EndHooks(as, 0, HookState::Undone);
		return undone;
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

	// Hooks

	bool PlaceHook(const char* plugin, const char* hook, uint64_t addr, void* proxy, void** original)
	{
		Plugin* as = ActivePlugin(plugin);
		if (!as || !hook)
			return false;

		SharedHook* placed = FindPackageHook(as, hook);
		if (placed && placed->current == HookState::Placed)
		{
			printfError("Can't place %s, %s placed it already", hook, DisplayName(placed->Owner).c_str());
			return false;
		}

		if (!PatchEntry(plugin, addr, proxy, original, hook))
			return false;

		SharedHook newHook = {};
		newHook.szId = hook;
		newHook.address = addr;
		newHook.Owner = as;
		newHook.current = HookState::Placed;
		SharedHooks.push_back(newHook);
		return true;
	}

	bool IsOtherPackageHook(const Plugin* plugin, const char* hook)
	{
		for (size_t i = 0; i < SharedHooks.size(); i++)
		{
			if (SharedHooks[i].szId == hook && !SamePackage(plugin, SharedHooks[i].Owner))
				return true;
		}

		return false;
	}

	bool ListenToHook(const char* plugin, const char* hook, void* fn, void* context)
	{
		Plugin* as = ActivePlugin(plugin);
		if (!as || !hook || !fn)
			return false;

		if (as->szPackage.empty())
		{
			as->notes.push_back(std::string("Couldn't listen to ") + hook + ", only plugins of one package share hooks");
			return false;
		}

		SharedHook* shared = FindPackageHook(as, hook);
		if (shared && shared->current == HookState::Placed)
		{
			HookListener listener = {};
			listener.Owner = as;
			listener.function = fn;
			listener.context = context;
			shared->listeners.push_back(listener);
			return true;
		}

		if (shared)
			as->notes.push_back(HookGoneText(*shared));
		else if (IsOtherPackageHook(as, hook))
			as->notes.push_back(std::string("Couldn't listen to ") + hook + ", it's from another package");
		else
			as->notes.push_back(std::string("Couldn't listen to ") + hook + ", nothing in " + as->szPackage + " hooks it");

		return false;
	}

	SharedHook* FindOwnHook(const char* plugin, const char* hook)
	{
		Plugin* as = ActivePlugin(plugin);
		for (size_t i = SharedHooks.size(); as && hook && i > 0; i--)
		{
			SharedHook& shared = SharedHooks[i - 1];
			if (shared.Owner == as && shared.current == HookState::Placed && shared.szId == hook)
				return &shared;
		}

		return nullptr;
	}

	int32_t CountListeners(const char* plugin, const char* hook)
	{
		SharedHook* shared = FindOwnHook(plugin, hook);
		if (!shared)
			return 0;

		return (int32_t)shared->listeners.size();
	}

	bool GetListener(const char* plugin, const char* hook, int32_t index, TTHListener* out)
	{
		SharedHook* shared = FindOwnHook(plugin, hook);
		if (!shared || !out || index < 0 || index >= (int32_t)shared->listeners.size())
			return false;

		const HookListener& listener = shared->listeners[index];
		out->function = listener.function;
		out->context = listener.context;
		out->szPlugin = listener.Owner->szId.c_str();
		return true;
	}

	// Content

	// Only below the plugin's own folder
	bool IsOwnFolder(const std::string& folder)
	{
		return !folder.empty() && folder.find("..") == std::string::npos && folder.find(':') == std::string::npos && folder[0] != '\\' && folder[0] != '/';
	}

	bool AddContentFolder(const char* plugin, const char* folder)
	{
		Plugin* owner = ActivePlugin(plugin);
		std::string sub = CONTENT_FOLDER;
		if (folder && *folder)
			sub = folder;

		if (!owner || !Host.AddFolder || !IsOwnFolder(sub))
			return false;

		std::string name = std::string(FOLDER) + "\\" + owner->szId + "\\" + sub;
		std::string path = FolderPath() + owner->szId + "\\" + sub;
		return Host.AddFolder(Widen(path).c_str(), Widen(name).c_str());
	}

	// Main menu

	bool AddMainMenuEntry(const char* plugin, const wchar_t* title, const wchar_t* description, TTHActionType* onPick)
	{
		Plugin* owner = ActivePlugin(plugin);
		if (!owner || !Host.AddMainMenuEntry)
			return false;

		return Host.AddMainMenuEntry(owner->szId.c_str(), title, description, onPick);
	}

	void LoadAll(const TTHMenu* menu, const FeatureLookup* features, const HostServices* host)
	{
		if (features)
			FeatureTable = *features;

		// ContentHost = addFolder;
		if (host)
			Host = *host;

		ContentTable.AddFolder = AddContentFolder;
		MainMenuTable.AddEntry = AddMainMenuEntry;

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

		HooksTable.Place = PlaceHook;
		HooksTable.Listen = ListenToHook;
		HooksTable.ListenerCount = CountListeners;
		HooksTable.GetListener = GetListener;

		HostSdk.version = TTH_SDK_VERSION;
		HostSdk.szHostName = HookInfo.szName;
		HostSdk.szHostVersion = HookInfo.szVersion;
		HostSdk.Log = Log;
		HostSdk.Menu = menu;
		HostSdk.Patch = &PatchTable;
		HostSdk.Events = &EventsTable;
		HostSdk.Has = HasNeed;
		HostSdk.Hooks = &HooksTable;
		HostSdk.Content = &ContentTable;
		HostSdk.MainMenu = &MainMenuTable;

		Scan();

		CIniReader stateIni((char*)StateFile::FileName());
		for (size_t i = 0; i < Plugins.size(); i++)
			Register(Plugins[i], stateIni);

		/*bool progress = true;
		while (progress)
		{
			progress = false;
			for (size_t i = 0; i < Plugins.size(); i++)
			{
				if (Plugins[i]->current == State::Registered && TryStart(Plugins[i]))
					progress = true;
			}
		}*/
		std::vector<Plugin*> order = StartOrder();
		for (size_t i = 0; i < order.size(); i++)
			TryStart(order[i]);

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

	bool HasSwitch(const Plugin* plugin)
	{
		return !plugin->szId.empty() && !IsCopy(plugin);
	}

	std::vector<std::string> Packages()
	{
		std::vector<std::string> packages;
		for (size_t i = 0; i < Plugins.size(); i++)
		{
			const std::string& package = Plugins[i]->szPackage;

			bool isListed = false;
			for (size_t j = 0; j < packages.size() && !isListed; j++)
				isListed = packages[j] == package;

			if (!package.empty() && !isListed)
				packages.push_back(package);
		}

		return packages;
	}

	NeedState GetNeedState(const Plugin* plugin, size_t index)
	{
		if (index >= plugin->needs.size())
			return NeedState::NotInstalled;

		return StateOfNeed(plugin->needs[index]);
	}

	std::string NeedText(const Plugin* plugin, size_t index)
	{
		if (index >= plugin->needs.size())
			return "";

		const TTHPluginNeed& need = plugin->needs[index];

		std::string text = NeedLabel(need);
		if (need.optional)
			text += ", optional";

		return text + " (" + NeedStateText(StateOfNeed(need)) + ")";
	}

	std::vector<std::string> Conflicts(const Plugin* plugin)
	{
		std::vector<std::string> lines;
		for (size_t i = 0; i < PatchConflicts.size(); i++)
		{
			const PatchConflict& conflict = PatchConflicts[i];

			std::string otherName = conflict.szOtherOwner;
			if (conflict.Other)
				otherName = DisplayName(conflict.Other);

			if (conflict.Owner == plugin)
				lines.push_back("Its " + conflict.szName + " conflicts with " + otherName + "'s " + conflict.szOtherName);
			else if (conflict.Other == plugin)
				lines.push_back("Its " + conflict.szOtherName + " conflicts with " + DisplayName(conflict.Owner) + "'s " + conflict.szName);
		}

		return lines;
	}
}
