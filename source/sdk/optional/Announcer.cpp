#include "sdk/game/mkutils.h"
#include "Announcer.h"

#include "sdk/core/Events.h"
#include "sdk/core/Features.h"
#include "sdk/core/IniReader.h"
#include "sdk/core/StateFile.h"
#include "sdk/game/mk12.h"
#include "sdk/game/Fight.h"
#include "sdk/patch/GamePatchManager.h"
#include "sdk/services/GameState.h"
#include "sdk/settings/eSettingsManager.h"
#include <cwchar>
#include <string>
#include <cstring>

namespace Announcer {
	struct AnnouncerVoice {
		const char*		szFighter;
		const wchar_t*	szLabel;
		const char*		szItemId;
	};
	static const AnnouncerVoice VOICES[] = {
		{ "Geras",		L"GERAS",			"GerasAnnouncer" },
		{ "JohnnyCage",	L"JOHNNY CAGE",		"JohnnyCageAnnouncer" },
		{ "LiuKang",	L"LIU KANG",		"LiuKangAnnouncer" },
		{ "ShangTsung",	L"SHANG TSUNG",		"ShangTsungAnnouncer" },
		{ "Sindel",		L"SINDEL",			"SindelAnnouncer" },
		{ "SubZero",	L"SUB-ZERO",		"SubZeroAnnouncer" },
		{ "OmniMan",	L"OMNI-MAN",		"OmniManAnnouncer" },
		{ "Mileena",	L"MILEENA",			"MileenaAnnouncer" },
		{ "Havik",		L"HAVIK",			"HavikAnnouncer" },
		{ "NoobSaibot",	L"NOOB SAIBOT",		"NoobSaibotAnnouncer" },
		{ "Ghostface",	L"GHOSTFACE",		"GhostfaceAnnouncer" },
		{ "Conan",		L"CONAN",			"ConanAnnouncer" },
		{ "T1000",		L"T-1000",			"T1000Announcer" },
	};
	constexpr const char* DEFAULT_ITEM 				= "DefaultAnnouncer";

	//constexpr uint32_t AUDIO_SETTINGS_VOICE			= 0x68;

	static std::vector<AnnouncerOption>		AllOptions;
	static uint32_t							audioSettingsVoice	= 0;
	static int								choice				= GAME;
	static const char*						AutoItem			= nullptr;
	static void*							lastAudioSettings	= nullptr;
	const char* AutoPick();

	const std::vector<AnnouncerOption>& Options()
	{
		if (AllOptions.empty())
		{
			AnnouncerOption option = {};
			option.szLabel = L"GAME";
			option.szValue = "Game";
			AllOptions.push_back(option);

			option = {};
			option.szLabel = L"AUTO";
			option.szValue = "Auto";
			AllOptions.push_back(option);

			option = {};
			option.szLabel = L"DEFAULT";
			option.szValue = DEFAULT_ITEM;
			AllOptions.push_back(option);

			for (size_t i = 0; i < _countof(VOICES); i++)
			{
				option = {};
				option.szLabel = VOICES[i].szLabel;
				option.szValue = VOICES[i].szItemId;
				AllOptions.push_back(option);
			}

			CIniReader Ini((char*)StateFile::FileName());
			char* saved = Ini.ReadString((char*)StateFile::LIVE, (char*)LIVE_KEY, "Game");

			for (int i = 0; i < (int)AllOptions.size(); i++)
			{
				if (!_stricmp(saved, AllOptions[i].szValue))
					choice = i;
			}

			if (!_stricmp(saved, "AutoGameplay"))
				choice = AUTO;

			delete[] saved;
		}

		return AllOptions;
	}

	bool IsReady()
	{
		return MK12::ApplyAnnouncer && MK12::EngineNameConstruct;
	}

	int Picked()
	{
		Options();
		return choice;
	}

	const char* Target(bool forMenus)
	{
		if (choice == GAME || (choice == AUTO && forMenus))
			return nullptr;

		if (choice == AUTO)
			return AutoItem;

		return Options()[choice].szValue;
	}

	void RestorePlayerSetting()
	{
		if (lastAudioSettings && MK12::AnnouncerSetter)
			MK12::AnnouncerSetter(lastAudioSettings, (MK12UE::FString*)((char*)lastAudioSettings + audioSettingsVoice));
	}

	void Apply(bool forMenus)
	{
		if (!IsReady() || GameState::IsOnline())
			return;

		const char* item = Target(forMenus);
		if (!item)
		{
			RestorePlayerSetting();
			return;
		}

		std::wstring Wide(item, item + strlen(item));

		uint64_t name = 0;
		MK12::EngineNameConstruct(&name, Wide.c_str(), 1);
		MK12::ApplyAnnouncer(0, &name, false);
	}

	void Pick(int index)
	{
		if (index < 0 || index >= (int)Options().size())
			return;

		choice = index;

		CIniReader Ini((char*)StateFile::FileName());
		Ini.WriteString((char*)StateFile::LIVE, (char*)LIVE_KEY, (char*)Options()[index].szValue);

		bool inFight = false;

		if (choice == AUTO)
		{
			AutoItem = AutoPick();
			inFight = AutoItem != nullptr;
		}

		Apply(!inFight);
	}

	struct HumanSearch {
		MK12UE::FNameInfoStruct*	lpOut;
		bool						found;
	};

	bool TakeHumanName(int32_t team, char* fighter, void* context)
	{
		// Avoid using the AI's fighter for the announcer if P1 was on the right side
		HumanSearch* search = (HumanSearch*)context;
		__try
		{
			MK12::FMainCharacterDefinition* definition = (MK12::FMainCharacterDefinition*)fighter;
			//if (*(uint8_t*)(fighter + Fight::FIGHTER_AI) != 0)
			if (definition->mAIDroneSettings.mDroneType != 0)
				return true;

			//*search->lpOut = *(MK12UE::FNameInfoStruct*)(fighter + Fight::FIGHTER_NAME);
			*search->lpOut = definition->mCharacter.ObjectID.AssetPathName;
			search->found = true;
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			// I don't remember why this is the only function that required a try/except block but without it it doesn't work.
			// TODO: Implement the function properly to avoid using try/except
		}
		return false;
	}

	bool ReadFirstHumanName(MK12UE::FNameInfoStruct* out)
	{
		HumanSearch search = {};
		search.lpOut = out;
		Fight::ForEachFighter(TakeHumanName, &search);
		return search.found;
	}

	const char* ItemFor(const char* fighter)
	{
		for (size_t i = 0; i < _countof(VOICES); i++)
		{
			if (!_stricmp(VOICES[i].szFighter, fighter))
				return VOICES[i].szItemId;
		}

		return nullptr;
	}

	std::string FighterName(MK12UE::FNameInfoStruct* nameInfo)
	{
		if (!MK12::UNameTable)
			return "";

		MK12UE::FName* name = MK12::NameTableIndexToFName(nameInfo);
		if (!name)
			return "";

		std::string fighter = name->ToStr();
		size_t dot = fighter.find_last_of('.');
		if (dot == std::string::npos)
			return fighter;

		return fighter.substr(dot + 1);
	}

	const char* AutoPick()
	{
		MK12UE::FNameInfoStruct nameInfo;
		if (!MK12::UNameTable || !ReadFirstHumanName(&nameInfo))
			return nullptr;

		std::string fighter = FighterName(&nameInfo);
		if (fighter.empty())
			return nullptr;

		if (SettingsMgr->ShouldLog(Log::Verbose))
			printf("Announcer: first human fighter is %s\n", fighter.c_str());

		return ItemFor(fighter.c_str());
	}

	void OnFightStartup()
	{
		Options();

		if (choice == GAME)
			return;

		if (choice == AUTO)
			AutoItem = AutoPick();

		Apply(false);
	}

	bool OnLadderReroll()
	{
		Options();

		if (!Target(false))
			return false;

		Apply(false);
		return true;
	}

	void OnMenuApplied(void* audioSettings)
	{
		lastAudioSettings = audioSettings;
		Options();

		if (Target(true))
			Apply(true);
	}

	__int64 __fastcall AnnouncerRerollProxy(void* audioSettings)
	{
		if (OnLadderReroll())
			return 0;

		return MK12::AnnouncerReroll(audioSettings);
	}

	__int64 __fastcall AnnouncerMenuApplyProxy(void* audioSettings, MK12UE::FString* itemId)
	{
		__int64 result = MK12::AnnouncerSetter(audioSettings, itemId);
		OnMenuApplied(audioSettings);
		return result;
	}

	void AnnouncerFightStart(void*)
	{
		if (Features::IsHooked(Features::Id::Announcer))
			OnFightStartup();
	}

	bool Hook()
	{
		printf("\n==AnnouncerHooks==\n");
		uint64_t patAddr;
		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pApplyAnnouncer, "ApplyAnnouncer");
		if (patAddr)
			MK12::ApplyAnnouncer = (MK12::ApplyAnnouncerType*)ProcessPatch::ResolveDestination(patAddr + 9);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pEngineNameConstruct, "EngineNameConstruct");
		if (patAddr)
			MK12::EngineNameConstruct = (MK12::EngineNameConstructType*)ProcessPatch::ResolveDestination(patAddr + 12);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pAnnouncerMenuApply, "AnnouncerMenuApply");
		if (patAddr)
			audioSettingsVoice = (uint32_t)ProcessPatch::GetMemberOffset(patAddr + 14); // lea rdx, [rbx+68h] // 0x68

		if (!MK12::ApplyAnnouncer || !MK12::EngineNameConstruct || !audioSettingsVoice
		   || !GamePatcher->ProxyByPattern(PatternsMgr->pAnnouncerMenuApply, "AnnouncerMenuApply", 26,
				AnnouncerMenuApplyProxy, &MK12::AnnouncerSetter, PATCH_JUMP)
		)
		{
			printfError("Announcer Override not working!");
			return false;
		}

		if (!GamePatcher->ProxyByPattern(PatternsMgr->pAnnouncerReroll, "AnnouncerReroll", 9,
				AnnouncerRerollProxy, &MK12::AnnouncerReroll, PATCH_CALL)
		)
			printfWarning("[Announcer Override]::ladder fights may re-roll a random announcer");

		//if (!Fight::ResolveFunctions())
		if (!Features::IsHooked(Features::Id::FightLayout))
			printfWarning("[Announcer Override]::AUTO uses your own setting");
		else if (!Fight::HookStart())
			printfWarning("[Announcer Override]::AUTO only works with MK1Hook");

		Events::AddHandler(Events::Id::FightStart, (void*)AnnouncerFightStart, nullptr, Events::Priority::Default);
		printfSuccess("Announcer Override On");
		return true;
	}
}
