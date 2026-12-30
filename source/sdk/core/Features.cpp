#include "sdk/game/mkutils.h"
#include "Features.h"

#include "IniReader.h"
#include "StateFile.h"
#include "sdk/core/ModFiles.h"
#include "sdk/patch/GamePatchManager.h"
#include <string>

namespace Features {
	struct FeatureEntry {
		FeatureDefinition	feature;
		bool				isDefined	= false;
		State				current		= State::Pending;
		Id					blocker		= Id::Max;
		int					patches		= 0;
		volatile bool		bActive		= false;
		// the volatile thing above, I just have to say that I still don't understand it
		// having it as a bool would sometimes use wrong values.
		// I suspected threading to be the issue since the game has multiple threads
		// But seems like without it then attract mode and other time-related stuff aren't consistent
		// I do not like using code I do not understand so if you can find a better way please issue a PR
		// Reference https://stackoverflow.com/questions/6995310/is-volatile-bool-for-thread-control-considered-wrong
	};
	static FeatureEntry Entries[(int)Id::Max];
	static std::vector<Id> HookOrder;
	static std::vector<Id> ShownOrder;

	static bool				isSetup			= false;
	static ULONGLONG		setupStart		= 0;
	static int				setupErrors		= 0;
	static int				setupWarnings	= 0;

	FeatureEntry* Find(Id which)
	{
		int index = (int)which;
		if (index < 0 || index >= (int)Id::Max || !Entries[index].isDefined)
			return nullptr;

		return &Entries[index];
	}

	const FeatureDefinition* FindByKey(const char* key)
	{
		if (!key)
			return nullptr;

		for (size_t i = 0; i < HookOrder.size(); i++)
		{
			const FeatureDefinition& feature = Entries[(int)HookOrder[i]].feature;
			if (feature.szIniKey && !_stricmp(feature.szIniKey, key))
				return &feature;
		}

		return nullptr;
	}

	void Transition(FeatureEntry& featureEntry, State to)
	{
		if (featureEntry.current != State::Pending || to == State::Pending)
		{
			printfError("Features: %ls can't go from state %d to %d", featureEntry.feature.szTitle, (int)featureEntry.current, (int)to);
			return;
		}

		featureEntry.current = to;
	}

	void Register(const FeatureDefinition& feature)
	{
		FeatureEntry& featureEntry = Entries[(int)feature.which];

		for (size_t i = 0; i < feature.needs.size(); i++)
		{
			if (!Find(feature.needs[i]))
				printfError("Features: %ls needs a feature that isn't defined before it", feature.szTitle);
		}

		if (!featureEntry.isDefined)
			HookOrder.push_back(feature.which);

		featureEntry.feature = feature;
		featureEntry.isDefined = true;
	}

	int ReadIniMode(const FeatureDefinition& feature)
	{
		CIniReader ini("");

		int mode = 0;
		if (feature.bIniDefault)
			mode = 1;

		char* saved = ini.ReadString((char*)feature.szIniSection, (char*)feature.szIniKey, feature.modes[mode].szIniValue);

		for (int i = 0; i < (int)feature.modes.size(); i++)
		{
			if (!_stricmp(saved, feature.modes[i].szIniValue))
				mode = i;
		}

		delete[] saved;
		return mode;
	}

	bool ReadIniSwitch(const FeatureDefinition& feature)
	{
		if (!feature.szIniKey || !feature.szIniSection)
			return true;

		if (!feature.modes.empty())
			return ReadIniMode(feature) != 0;

		CIniReader ini("");
		return ini.ReadBoolean((char*)feature.szIniSection, (char*)feature.szIniKey, feature.bIniDefault);
	}

	int StartupMode(Id which)
	{
		const FeatureDefinition* feature = Get(which);
		if (!feature->modes.empty())
			return ReadIniMode(*feature);

		if (ReadIniSwitch(*feature))
			return 1;

		return 0;
	}

	bool ReadLiveSwitch(const FeatureDefinition& feature)
	{
		CIniReader Ini((char*)StateFile::FileName());
		return Ini.ReadBoolean((char*)StateFile::LIVE, (char*)feature.szIniKey, feature.bLiveDefault);
	}

	void BeginSetup()
	{
		if (isSetup)
			return;

		isSetup = true;
		setupStart = GetTickCount64(); // Start timing setup
		setupErrors = PrintGate::Errors();
		setupWarnings = PrintGate::Warnings();
		PrintGate::SetFileOnly(!SettingsMgr->ShouldLog(Log::Verbose));
	}

	void HookAll()
	{
		for (size_t i = 0; i < HookOrder.size(); i++)
		{
			FeatureEntry& featureEntry = Entries[(int)HookOrder[i]];
			const FeatureDefinition& feature = featureEntry.feature;

			if (!ReadIniSwitch(feature))
			{
				Transition(featureEntry, State::Disabled);
				continue;
			}

			for (size_t j = 0; j < feature.needs.size(); j++)
			{
				FeatureEntry* needed = Find(feature.needs[j]);
				if (!needed || needed->current != State::Hooked)
				{
					featureEntry.blocker = feature.needs[j];
					break;
				}
			}

			if (featureEntry.blocker != Id::Max)
			{
				printfWarning("%ls: needs %ls, skipped", feature.szTitle, Find(featureEntry.blocker) ? Find(featureEntry.blocker)->feature.szTitle : L"?");
				Transition(featureEntry, State::Blocked);
				continue;
			}

			int before = GamePatcher->AppliedCount();
			bool isHooked = !feature.hook || feature.hook();
			featureEntry.patches = GamePatcher->AppliedCount() - before;
			if (!isHooked)
			{
				Transition(featureEntry, State::Failed);
				continue;
			}

			Transition(featureEntry, State::Hooked);
			featureEntry.bActive = feature.type != Kind::Live || ReadLiveSwitch(feature);

			if (feature.onSwitch)
				feature.onSwitch(featureEntry.bActive);
		}
	}

	void ReadyAll()
	{
		for (size_t i = 0; i < HookOrder.size(); i++)
		{
			FeatureEntry& featureEntry = Entries[(int)HookOrder[i]];
			if (featureEntry.current != State::Hooked || !featureEntry.feature.ready)
				continue;

			if (!featureEntry.feature.ready())
				printfError("%ls: failed to get ready", featureEntry.feature.szTitle);
		}
	}

	FeatureDefinition CreateBlankDefinition()
	{
		FeatureDefinition blank = {};
		blank.which = Id::Max;
		blank.type = Kind::Hidden;
		blank.szTitle = L"";
		blank.szDescription = L"";
		return blank;
	}

	const FeatureDefinition* Get(Id which)
	{
		static FeatureDefinition none = CreateBlankDefinition();

		FeatureEntry* featureEntry = Find(which);
		if (!featureEntry)
			return &none;

		return &featureEntry->feature;
	}

	State GetState(Id which)
	{
		FeatureEntry* featureEntry = Find(which);
		if (!featureEntry)
			return State::Disabled;

		return featureEntry->current;
	}

	Id BlockedBy(Id which)
	{
		FeatureEntry* featureEntry = Find(which);
		if (!featureEntry)
			return Id::Max;

		return featureEntry->blocker;
	}

	bool HasStartupSwitch(Id which)
	{
		const FeatureDefinition* feature = Get(which);
		return feature->szIniKey && feature->szIniSection && feature->type != Kind::Hidden;
	}

	bool IsHooked(Id which)
	{
		return GetState(which) == State::Hooked;
	}

	bool IsActive(Id which)
	{
		FeatureEntry* featureEntry = Find(which);
		return featureEntry && featureEntry->current == State::Hooked && featureEntry->bActive;
	}

	bool IsKeyActive(const char* key)
	{
		const FeatureDefinition* feature = FindByKey(key);
		return feature && IsActive(feature->which);
	}

	const wchar_t* KeyTitle(const char* key)
	{
		const FeatureDefinition* feature = FindByKey(key);
		if (!feature)
			return nullptr;

		return feature->szTitle;
	}

	void SetActive(Id which, bool isActive)
	{
		FeatureEntry* featureEntry = Find(which);
		if (!featureEntry || featureEntry->current != State::Hooked || featureEntry->feature.type != Kind::Live)
			return;

		featureEntry->bActive = isActive;
		if (featureEntry->feature.onSwitch)
			featureEntry->feature.onSwitch(isActive);

		CIniReader Ini((char*)StateFile::FileName());
		Ini.WriteBoolean((char*)StateFile::LIVE, (char*)featureEntry->feature.szIniKey, isActive);
	}

	std::wstring Explain(Id which)
	{
		switch (GetState(which))
		{
		case State::Pending:
			return L"Not ready"; // Not applied yet, either still loading or sth went wrong
		case State::Hooked:
			return L"";
		case State::Disabled:
			return L"Setting turned off, requires a restart after toggle."; // Hook patches that are on init
		case State::Failed:
			return L"Pattern failed to be found or patch did not land."; // Hook patches that are on but failed to hook
		case State::Blocked:
			return std::wstring(L"Needs ") + Get(BlockedBy(which))->szTitle + L", which isn't active."; // Depends on the other hooks, uses the new ModRegistry
		default:
			return L"Off"; // NOT a user decision // How did we reach here?
		}
	}

	void PrintSummary()
	{
		if (isSetup)
		{
			isSetup = false;
			PrintGate::SetFileOnly(false);

			double seconds = (double)(GetTickCount64() - setupStart) / 1000.0;

			int categories = 0;
			for (size_t i = 0; i < HookOrder.size(); i++)
			{
				if (Entries[(int)HookOrder[i]].patches > 0)
					categories++;
			}

			int errors = PrintGate::Errors() - setupErrors;
			int warnings = PrintGate::Warnings() - setupWarnings;
			printf("\n");
			if (!errors && !warnings)
				printfSuccess("Patched %d across %d categories in %.1fs", GamePatcher->AppliedCount(), categories, seconds);
			else
				printfWarning("Patched %d across %d categories in %.1fs, %d error%s and %d warning%s in %s", GamePatcher->AppliedCount(),
					categories, seconds, errors, errors == 1 ? "" : "s", warnings, warnings == 1 ? "" : "s", ModFiles::Log());
		}

		printf("\n==Features==\n");

		for (int i = 0; i < ShownCount(); i++)
		{
			FeatureEntry& featureEntry = Entries[(int)ShownAt(i)];
			if (!featureEntry.isDefined)
				continue;

			const wchar_t* title = featureEntry.feature.szTitle;

			switch (featureEntry.current)
			{
			case State::Hooked:
				printfSuccess("%ls: on%s", title, featureEntry.feature.type == Kind::Live && !featureEntry.bActive ? " (switched off in MODS)" : "");
				break;
			case State::Disabled:
				printfInfo("%ls: off in the ini", title);
				break;
			case State::Failed:
				printfError("%ls: failed", title);
				break;
			case State::Blocked:
				printfWarning("%ls: blocked by %ls", title, Get(featureEntry.blocker)->szTitle);
				break;
			default:
				break;
			}
		}
	}

	void ShowInOrder(const Id* order, int count)
	{
		ShownOrder.assign(order, order + count);
	}

	int ShownCount()
	{
		if (ShownOrder.empty())
			return (int)HookOrder.size();

		return (int)ShownOrder.size();
	}

	Id ShownAt(int index)
	{
		if (ShownOrder.empty())
			return HookOrder[index];

		return ShownOrder[index];
	}
}
