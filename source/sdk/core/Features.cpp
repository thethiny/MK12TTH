#include "../game/mkutils.h"

#include "Features.h"
#include "IniReader.h"
#include "StateFile.h"
#include <string>

namespace Features {
	struct FeatureEntry {
		FeatureDefinition	feature;
		bool				isDefined	= false;
		State				current		= State::Pending;
		Id					blocker		= Id::Count;
		volatile bool		bActive		= false;
		// the volatile thing above, I just have to say that I still don't understand it
		// having it as a bool would sometimes use wrong values.
		// I suspected threading to be the issue since the game has multiple threads
		// But seems like without it then attract mode and other time-related stuff aren't consistent
		// I do not like using code I do not understand so if you can find a better way please issue a PR
		// Reference https://stackoverflow.com/questions/6995310/is-volatile-bool-for-thread-control-considered-wrong
	};
	static FeatureEntry Entries[(int)Id::Count];
	static std::vector<Id> InstallOrder;

	FeatureEntry* Find(Id which)
	{
		int index = (int)which;
		if (index < 0 || index >= (int)Id::Count || !Entries[index].isDefined)
			return nullptr;

		return &Entries[index];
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

	void Define(const FeatureDefinition& feature)
	{
		FeatureEntry& featureEntry = Entries[(int)feature.which];

		for (size_t i = 0; i < feature.needs.size(); i++)
		{
			if (!Find(feature.needs[i]))
				printfError("Features: %ls needs a feature that isn't defined before it", feature.szTitle);
		}

		if (!featureEntry.isDefined)
			InstallOrder.push_back(feature.which);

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

	void InstallAll()
	{
		for (size_t i = 0; i < InstallOrder.size(); i++)
		{
			FeatureEntry& featureEntry = Entries[(int)InstallOrder[i]];
			const FeatureDefinition& feature = featureEntry.feature;

			if (!ReadIniSwitch(feature))
			{
				Transition(featureEntry, State::Disabled);
				continue;
			}

			for (size_t j = 0; j < feature.needs.size(); j++)
			{
				FeatureEntry* needed = Find(feature.needs[j]);
				if (!needed || needed->current != State::Installed)
				{
					featureEntry.blocker = feature.needs[j];
					break;
				}
			}

			if (featureEntry.blocker != Id::Count)
			{
				printfWarning("%ls: needs %ls, skipped", feature.szTitle, Find(featureEntry.blocker) ? Find(featureEntry.blocker)->feature.szTitle : L"?");
				Transition(featureEntry, State::Blocked);
				continue;
			}

			bool isInstalled = !feature.install || feature.install();
			if (!isInstalled)
			{
				Transition(featureEntry, State::Failed);
				continue;
			}

			Transition(featureEntry, State::Installed);
			featureEntry.bActive = feature.type != Kind::Live || ReadLiveSwitch(feature);

			if (feature.onSwitch)
				feature.onSwitch(featureEntry.bActive);
		}
	}

	FeatureDefinition CreateBlankDefinition()
	{
		FeatureDefinition blank = {};
		blank.which = Id::Count;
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
			return Id::Count;

		return featureEntry->blocker;
	}

	bool HasStartupSwitch(Id which)
	{
		const FeatureDefinition* feature = Get(which);
		return feature->szIniKey && feature->szIniSection && feature->type != Kind::Hidden;
	}

	bool IsInstalled(Id which)
	{
		return GetState(which) == State::Installed;
	}

	bool IsActive(Id which)
	{
		FeatureEntry* featureEntry = Find(which);
		return featureEntry && featureEntry->current == State::Installed && featureEntry->bActive;
	}

	void SetActive(Id which, bool isActive)
	{
		FeatureEntry* featureEntry = Find(which);
		if (!featureEntry || featureEntry->current != State::Installed || featureEntry->feature.type != Kind::Live)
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
		case State::Installed:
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
		printf("\n==Features==\n");

		for (int i = 0; i < (int)Id::Count; i++)
		{
			FeatureEntry& featureEntry = Entries[i];
			if (!featureEntry.isDefined)
				continue;

			const wchar_t* title = featureEntry.feature.szTitle;

			switch (featureEntry.current)
			{
			case State::Installed:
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
}
