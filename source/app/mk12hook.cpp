#include "mk12hook.h"

#include "../sdk/core/Events.h"
#include "../sdk/core/Features.h"
#include "../sdk/core/HookInfo.h"
#include "../sdk/game/AGBinary.h"
#include "../sdk/mk1hook/sdk.h"
#include "../sdk/optional/Announcer.h"
#include "../sdk/optional/OnlineIds.h"
#include "../sdk/optional/AttractMode.h"
#include "../sdk/patch/GamePatchManager.h"
#include "../sdk/services/Input.h"
#include "../sdk/services/PakMods.h"
#include "../sdk/services/MainMenu.h"
#include "../sdk/services/GameState.h"
#include "../sdk/services/GameToast.h"
#include "../sdk/services/PauseMenu.h"
#include "../sdk/services/EngineConfig.h"
#include "../sdk/services/GameMessageBox.h"
#include "ModMenu.h"
#include "FloydFight.h"
#include "FloydTower.h"
#include "ModSettings.h"
#include "FloydTowerAlert.h"

HookMetadata::CheatsStruct			HookMetadata::sCheatsStruct;
HookMetadata::LibMapsStruct			HookMetadata::sLFS;
HookMetadata::FloydCluesInfo		HookMetadata::CurrentFloydInfo;
HookMetadata::TacoTowerInfo			HookMetadata::CurrentTacoInfo;

namespace MK12Hook::Proxies {

	MK12::TArray<uint32_t>* __fastcall GenerateFloydCluesFromHashProxy(MK12::TArray<uint32_t>* ArrayLocation, uint64_t ShuffleSeed, uint64_t unk, uint64_t unk2)
	{
		// Use hash to create 10 challenges - Full research + code already on github
		if (!Features::IsActive(Features::Id::FloydTracking))
			return MK12::GenerateFloydCluesFromHash(ArrayLocation, ShuffleSeed, unk, unk2);

		if (SettingsMgr->ShouldLogFloyd())
			printf("Floyd Shuffle Seed: %llX\n", (uint64_t)ShuffleSeed);

		MK12::TArray<uint32_t>* ReturnedArrayLocation = MK12::GenerateFloydCluesFromHash(ArrayLocation, ShuffleSeed, unk, unk2);

		if (ReturnedArrayLocation && ReturnedArrayLocation->Data)
		{
			// Store the data
			uint32_t newUserProfileHash = (uint32_t)(ShuffleSeed >> 32);

			uint32_t newFloydEncounters = (uint32_t)(ShuffleSeed & 0xFFFFFFFF);

			{
				HookMetadata::CurrentFloydInfo.hasClues = true;
				HookMetadata::CurrentFloydInfo.Clues.clear();

				for (uint8_t i = 0; i < ReturnedArrayLocation->ElementsCount; i++)
				{
					HookMetadata::CurrentFloydInfo.Clues.push_back((uint8_t)ReturnedArrayLocation->Data[i] + 1);
				}

				HookMetadata::CurrentFloydInfo.UserProfileHash = newUserProfileHash;
				HookMetadata::CurrentFloydInfo.FloydEncounters = newFloydEncounters;
			}

			printf("Floyd Challenges: ");

			for (int32_t i = 0; i < ReturnedArrayLocation->ElementsCount; ++i)
			{
				printf("%i ", (uint32_t)ReturnedArrayLocation->Data[i] + 1);
			}

			printf("\n");
		}
		else
		{
			printfError("Couldn't Read Floyd Challenges!\n");
		}

		return ReturnedArrayLocation;
	}

	uint32_t __fastcall CustomCityHashProxy(wchar_t** StringToHash)
	{
		// Hash the floyd string
		if (!Features::IsActive(Features::Id::FloydTracking))
			return MK12::CustomCityHash(StringToHash);

		if (StringToHash && *StringToHash)
		{
			if (SettingsMgr->ShouldLogFloyd())
				printf("StringToHash: %ls\n", *StringToHash);

			OnlineIds::Store(*StringToHash);
		}
		else
		{
			printfError("StringToHash Is Empty!\n");
		}

		uint32_t HashResult = MK12::CustomCityHash(StringToHash);

		if (SettingsMgr->ShouldLogFloyd())
			printf("HashResult: %X\n", (uint32_t)HashResult);

		return HashResult;
	}

	uint32_t __fastcall TacoCityHashProxy(wchar_t** StringToHash)
	{
		uint32_t HashResult = MK12::CustomCityHash(StringToHash);

		if (!Features::IsActive(Features::Id::FloydTracking))
			return HashResult;

		if (HashResult != HookMetadata::CurrentTacoInfo.UserProfileHash)
		{
			HookMetadata::CurrentTacoInfo.UserProfileHash = HashResult;

			if (SettingsMgr->ShouldLogFloyd())
			{
				if (StringToHash && *StringToHash)
					printf("Taco StringToHash: %ls\n", *StringToHash);
				else
					printf("Taco StringToHash: <empty>\n");

				printf("Taco HashResult: %X\n", HashResult);
			}

			if (!SettingsMgr->bFloydTowerFromGame)
				FloydTower::LogSchedule(HashResult);
		}

		return HashResult;
	}

	__int64 __fastcall TacoScheduleProxy(MK12::UTacoTowerSchedule* schedule, int64_t nowTicks)
	{
		__int64 result = MK12::UpdateTacoSchedule(schedule, nowTicks);

		if (!schedule || !Features::IsActive(Features::Id::FloydTracking))
			return result;

		MK12::FTacoTowerEntry* today = nullptr;

		for (int32_t i = 0; i < schedule->Entries.ElementsCount; i++)
		{
			MK12::FTacoTowerEntry* entry = &schedule->Entries.Data[i];
			if (!today || entry->StartTicks > today->StartTicks)
				today = entry;
		}

		int64_t start = 0, end = 0;
		if (today && Features::IsHooked(Features::Id::FloydFight) && FloydFight::MoveTowerSlot(nowTicks, today->StartTicks, today->EndTicks, start, end))
		{
			today->StartTicks = start;
			today->EndTicks = end;
		}

		std::vector<FloydTower::TowerWindow> windows;

		for (int32_t i = 0; i < schedule->Entries.ElementsCount; i++)
		{
			MK12::FTacoTowerEntry* entry = &schedule->Entries.Data[i];

			FloydTower::TowerWindow towerWindow;
			towerWindow.start = FloydTower::TicksToUnix(entry->StartTicks);
			towerWindow.end = FloydTower::TicksToUnix(entry->EndTicks);
			towerWindow.slot = FloydTower::SlotFromSplineName(entry->SplineName.c_str());
			windows.push_back(towerWindow);
		}

		if (FloydTower::SetGameWindows(windows))
		{
			if (SettingsMgr->ShouldLogFloyd())
			{
				printf("Taco Schedule: %d entries\n", schedule->Entries.ElementsCount);

				for (int32_t i = 0; i < schedule->Entries.ElementsCount; i++)
				{
					MK12::FTacoTowerEntry* entry = &schedule->Entries.Data[i];
					printf("  %ls @ %ls: %lld -> %lld\n", entry->LadderName.c_str(), entry->SplineName.c_str(), entry->StartTicks, entry->EndTicks);
				}
			}

			FloydTower::LogGameSchedule();
		}

		return result;
	}

	bool __fastcall AttractModeIdleProxy(void* modeManager, void* modeClass)
	{
		if (AttractMode::ShouldRestartTimer())
			return false;

		return MK12::IsModeOnTop(modeManager, modeClass);
	}

	bool __fastcall BootScreenWaitProxy(int32_t firstBootFrames, int32_t frames, int32_t counter)
	{
		static int32_t lastFrames = -1;
		if (frames != lastFrames)
		{
			lastFrames = frames;

			if (SettingsMgr->ShouldLog(Log::Debug))
				printf("Fast Boot: A boot screen goes on right away instead of waiting %d frames\n", firstBootFrames > frames ? firstBootFrames : frames);
		}

		return true;
	}

	bool __fastcall StudioLogosProxy(const wchar_t* name, int32_t A, int32_t B, int32_t C, int32_t D, void* out)
	{
		if (SettingsMgr->ShouldLog(Log::Debug))
			printf("Fast Boot: Skipped the studio logos\n");

		return false;
	}

	bool __fastcall SkipBootMovieProxy(const wchar_t* commandLine, const wchar_t* param)
	{
		if (SettingsMgr->ShouldLog(Log::Debug))
			printf("Fast Boot: Skipped the intro movie\n");

		return true;
	}

	uint8_t* __fastcall FloydSetLevelProxy(uint8_t* AI, uint8_t level)
	{
		uint8_t ours = 0;
		if (!FloydFight::OverrideLevel(level, ours))
			return MK12::FloydSetLevel(AI, level);

		return MK12::FloydSetLevel(AI, ours);
	}

	__int64 __fastcall AnnouncerRerollProxy(void* audioSettings)
	{
		if (Announcer::OnLadderReroll())
			return 0;

		return MK12::AnnouncerReroll(audioSettings);
	}

	__int64* __fastcall FightStartupProxy(void* mode)
	{
		if (!MK12HOOKSDK::IsOK())
			Hooks::FightStarting();

		return MK12::FightStartup(mode);
	}

	__int64 __fastcall AnnouncerMenuApplyProxy(void* audioSettings, MK12::FString* itemId)
	{
		__int64 result = MK12::AnnouncerSetter(audioSettings, itemId);
		Announcer::OnMenuApplied(audioSettings);
		return result;
	}

	char __fastcall TowersSetupProxy(void* tacoSchedule)
	{
		char result = MK12::TowersSetup(tacoSchedule);
		FloydTowerAlert::OnTowersEntered(tacoSchedule);
		return result;
	}

	MK12::FKlassicLadderSecretFightData* __fastcall SetupSecretFightConditionsProxy(MK12::FKlassicLadderSecretFightData* mSecretFightData)
	{
		MK12::UKlassicTowerSecretFightData* mKlassicTowerSecretFightInstance = (MK12::UKlassicTowerSecretFightData*)(((uint64_t)(mSecretFightData)) - MK12::KlassicTowerSecretFightDataOffset);

		if (SettingsMgr->ShouldLog(Log::Debug))
		{
			printf("SecretFightData @ %p\n", mSecretFightData);
			printf("KlassicTowerSecretFightData @ %p\n", mKlassicTowerSecretFightInstance);
		}

		MK12::FKlassicLadderSecretFightData* mSecretFightDataRet = MK12::SetupSecretFightConditions(mSecretFightData);

		if (!Features::IsActive(Features::Id::FightMetadataLog))
			return mSecretFightDataRet;

		if (mKlassicTowerSecretFightInstance)
		{
			MK12::FMissionBuildStep_KlassicTowerSecretFight& secretFightRules = mKlassicTowerSecretFightInstance->mSecretFightRulesBuildStep;

			printf("Floyd mDifficultyMaps: ");

			for (int i = 0; i < secretFightRules.mDifficultyMap.ElementsCount; i++)
			{
				printf("%02X ", secretFightRules.mDifficultyMap.Data[i]);
			}

			printf("\n");
		}

		char FightingStatCondition[]		= "LadderSecretFightCondition_FightingStatCondition";
		char MultiFightingStatCondition[]	= "LadderSecretFightCondition_MultiFightingStatCondition";
		char MoveTraceCondition[]			= "LadderSecretFightCondition_MoveTraceConditions";
		char ProfileStatCondition[]			= "LadderSecretFightCondition_ProfileStatCondition";

		// Start deserialization
		for (int i = 0; i < mSecretFightData->mConditions.ElementsCount; i++)
		{
			MK12::FKlassicLadderSecretFightCondition* CurrentCondition = MK12::TArrayHelpers::index<MK12::FKlassicLadderSecretFightCondition>(mSecretFightData->mConditions, i);
			if (!CurrentCondition || !CurrentCondition->StructPtrType || !CurrentCondition->StructPtrInstance)
				continue;

			MK12::FName* ScriptType = MK12::NameTableIndexToFName(&CurrentCondition->StructPtrType->ScriptClass);
			if (!ScriptType)
				continue;

			printf("Floyd Challenge %d - %s\n\tType %s\n", CurrentCondition->Index, MK12::EnumMaps::Find(MK12::EnumMaps::FloydChallengeMap, CurrentCondition->Index), FNAME_STR(ScriptType));

			if (!CurrentCondition->enable)
			{
				printf("Disabled!");
				continue;
			}

			if (strncmp(ScriptType->Name, FightingStatCondition, ScriptType->GetSize()) == 0)
			{
				MK12::FLadderSecretFightCondition_FightingStatCondition* RetypedCondition = static_cast<MK12::FLadderSecretFightCondition_FightingStatCondition*>(CurrentCondition->StructPtrInstance);
				MK12::Remake::SecretFight::PrintTypedConditions(RetypedCondition);
			}
			else if (strncmp(ScriptType->Name, MultiFightingStatCondition, ScriptType->GetSize()) == 0)
			{
				MK12::FLadderSecretFightCondition_MultiFightingStatCondition* RetypedCondition = static_cast<MK12::FLadderSecretFightCondition_MultiFightingStatCondition*>(CurrentCondition->StructPtrInstance);
				MK12::Remake::SecretFight::PrintTypedConditions(RetypedCondition);
			}
			else if (strncmp(ScriptType->Name, MoveTraceCondition, ScriptType->GetSize()) == 0)
			{
				MK12::FLadderSecretFightCondition_MoveTraceConditions* RetypedCondition = static_cast<MK12::FLadderSecretFightCondition_MoveTraceConditions*>(CurrentCondition->StructPtrInstance);
				MK12::Remake::SecretFight::PrintTypedConditions(RetypedCondition);
			}
			else if (strncmp(ScriptType->Name, ProfileStatCondition, ScriptType->GetSize()) == 0)
			{
				MK12::FLadderSecretFightCondition_ProfileStatCondition* RetypedCondition = static_cast<MK12::FLadderSecretFightCondition_ProfileStatCondition*>(CurrentCondition->StructPtrInstance);
				MK12::Remake::SecretFight::PrintTypedConditions(RetypedCondition);
			}

			if (!CurrentCondition->CanCheckDuringFight)
			{
				printf("* Notification pops up after the match!\n");
			}

			printf("\n");
		}

		return mSecretFightDataRet;
	}

};

// Hooks
namespace MK12Hook::Hooks {

	void AttractModeTick(void*)
	{
		AttractMode::Tick();
	}

	bool AttractModeHooks()
	{
		printf("\n==AttractModeHooks==\n");
		Events::Add(Events::Id::FrameTick, (void*)AttractModeTick, nullptr, Events::Priority::AttractMode);
		uint64_t limitAt = GamePatcher->ResolvePattern(SettingsMgr->pAttractModeLimit, "AttractModeLimit");
		bool isHooked = limitAt && AttractMode::Init(limitAt + 14)
		               && GamePatcher->ProxyByPattern(SettingsMgr->pAttractModeIdle, "AttractModeIdle", 6,
				MK12Hook::Proxies::AttractModeIdleProxy, &MK12::IsModeOnTop, PATCH_CALL);
		if (!isHooked)
		{
			printfError("Attract Mode Switch not working!");
			return false;
		}

		uint64_t findAt = GamePatcher->ResolvePattern(SettingsMgr->pFindScript, "FindScript");
		if (findAt && *(uint8_t*)(findAt + 14) == 0xE8)
			MK12::FindScript = (MK12::FindScriptType*)ProcessPatch::ResolveDestination(findAt + 14);

		AttractMode::InitTitle();

		AttractMode::SetDelay(AttractMode::FromIni(SettingsMgr->szAttractModeDelay.c_str()));

		if (AttractMode::IsTitleReady())
			printfSuccess("Attract Mode Switch On");
		else
			printfWarning("Attract Mode Switch On for the main menu only: the title screen keeps the game's delay");

		return true;
	}

	bool FloydTrackingHooks()
	{
		printf("\n==FloydTrackingHooks==\n");

		int HooksCtr = 0;

		int ExpectedHooksCtr = 4;
		if (SettingsMgr->bFloydTowerFromGame)
			ExpectedHooksCtr = 5;

		HooksCtr += GamePatcher->ProxyByPattern(SettingsMgr->pGetChallengesFromHash, "GetChallengesFromHash", 14,
			MK12Hook::Proxies::GenerateFloydCluesFromHashProxy, &MK12::GenerateFloydCluesFromHash, PATCH_CALL);

		HooksCtr += GamePatcher->ProxyByPattern(SettingsMgr->pGetFloydHashInputString, "GetFloydHashInputString", 11,
			MK12Hook::Proxies::CustomCityHashProxy, &MK12::CustomCityHash, PATCH_CALL);

		HooksCtr += GamePatcher->ProxyByPattern(SettingsMgr->pGetFloydHashInputString2, "GetFloydHashInputString2", 11,
			MK12Hook::Proxies::CustomCityHashProxy, &MK12::CustomCityHash, PATCH_CALL);

		HooksCtr += GamePatcher->ProxyByPattern(SettingsMgr->pGetTacoHashInputString, "GetTacoHashInputString", 10,
			MK12Hook::Proxies::TacoCityHashProxy, &MK12::CustomCityHash, PATCH_CALL);

		if (_stricmp(SettingsMgr->szFloydTowerMode.c_str(), "Game") && _stricmp(SettingsMgr->szFloydTowerMode.c_str(), "Calculated"))
			printfWarning("Unknown szFloydTowerMode \"%s\", using Game", SettingsMgr->szFloydTowerMode.c_str());

		if (SettingsMgr->bFloydTowerFromGame)
		{
			HooksCtr += GamePatcher->ProxyByPattern(SettingsMgr->pGetTacoSchedule, "GetTacoSchedule", 14,
				MK12Hook::Proxies::TacoScheduleProxy, &MK12::UpdateTacoSchedule, PATCH_CALL);
		}

		printfInfo("Floyd Tower Mode: %s", SettingsMgr->bFloydTowerFromGame ? "Game" : "Calculated");

		if (HooksCtr == ExpectedHooksCtr)
			printfSuccess("Floyd Tracking On");
		else if (HooksCtr)
			printfWarning("Not all Floyd Trackers functioning!");
		else
			printfError("Floyd Tracking not working!");

		return HooksCtr == ExpectedHooksCtr;
	}

	void FloydTowerAlertTick(void*)
	{
		FloydTowerAlert::Tick();
	}

	bool FloydTowerAlertHooks()
	{
		printf("\n==FloydTowerAlertHooks==\n");
		Events::Add(Events::Id::FrameTick, (void*)FloydTowerAlertTick, nullptr, Events::Priority::FloydTowerAlert);
		MK12::GetFloydVictories = (MK12::GetFloydVictoriesType*)GamePatcher->ResolvePattern(SettingsMgr->pGetFloydVictories, "GetFloydVictories");
		MK12::GetStatsContainer = (MK12::GetStatsContainerType*)GamePatcher->ResolvePattern(SettingsMgr->pGetStatsContainer, "GetStatsContainer");
		MK12::GetProfileStat = (MK12::GetProfileStatType*)GamePatcher->ResolvePattern(SettingsMgr->pGetProfileStat, "GetProfileStat");

		uint64_t patAddr = GamePatcher->ResolvePattern(SettingsMgr->pGetProfileStatBits, "GetProfileStatBits");
		if (patAddr)
			MK12::GetProfileStatBits = (MK12::GetProfileStatBitsType*)ProcessPatch::ResolveDestination(patAddr + 11);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pFloydSeed, "FloydSeed");
		if (patAddr && *(uint8_t*)(patAddr + 0x34) == 0xE8)
			MK12::FloydProfileHash = (MK12::FloydProfileHashType*)ProcessPatch::ResolveDestination(patAddr + 0x34);

		if (!MK12::FloydProfileHash)
			printfWarning("Floyd Tower Alert: Floyd's challenges show once a tower starts");

		if (!MK12::GetFloydVictories || !GamePatcher->ProxyByPattern(SettingsMgr->pTowersSetup, "TowersSetup", 16, MK12Hook::Proxies::TowersSetupProxy, &MK12::TowersSetup, PATCH_CALL))
		{
			printfError("Floyd Tower Alert not working!");
			return false;
		}

		if (!MK12::GetStatsContainer || !MK12::GetProfileStat)
			printfWarning("Floyd Tower Alert: no Floyd stats in PROFILE");

		printfSuccess("Floyd Tower Alert On");
		return true;
	}

	static int32_t* keepRunningFlag = nullptr;
	static bool keepRunningForced = false;
	static int32_t keepRunningGameValue = 0;
	static uint8_t* focusLostFlag = nullptr;

	bool KeepRunningHooks()
	{
		printf("\n==KeepRunningHooks==\n");
		uint64_t patAddr = GamePatcher->ResolvePattern(SettingsMgr->pKeepRunning, "KeepRunning");
		if (!patAddr)
			return false;

		keepRunningFlag = (int32_t*)ProcessPatch::ResolveDestination(patAddr, 2, 7, 4);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pFocusLost, "FocusLost");

		bool isStep = false;

		if (patAddr)
		{
			focusLostFlag = (uint8_t*)ProcessPatch::ResolveDestination(patAddr + 6, 2, 7, 4);
			isStep = GamePatcher->ProxyCallAt(patAddr + 13, MK12Hook::Proxies::FocusLostStepProxy, &MK12::FocusLostStep, PATCH_CALL, "FocusLost");
			if (isStep)
				printfSuccess("FocusLost Hooked");
		}

		bool isPause = focusLostFlag && GamePatcher->ProxyByPattern(SettingsMgr->pFocusLostPause, "FocusLostPause", 8, MK12Hook::Proxies::FocusLostPauseProxy, &MK12::FocusLostPause, PATCH_JUMP);
		if (!isStep || !isPause)
			printfWarning("Keep Running: some screens may still pause without focus");

		printfSuccess("Keep Running On");
		return true;
	}

	void SetKeepRunning(bool isOn)
	{
		if (!keepRunningFlag)
			return;

		if (isOn)
		{
			if (!keepRunningForced)
				keepRunningGameValue = *keepRunningFlag;

			keepRunningForced = true;

			int32_t on = 1;
			GamePatcher->WriteData(keepRunningFlag, &on, sizeof(on), "KeepRunning");
		}
		else if (keepRunningForced)
		{
			keepRunningForced = false;

			if (*keepRunningFlag == 1)
				GamePatcher->WriteData(keepRunningFlag, &keepRunningGameValue, sizeof(keepRunningGameValue), "KeepRunning");
		}
	}
}

namespace MK12Hook::Proxies {
	void __fastcall FocusLostStepProxy()
	{
		MK12::FocusLostStep();

		if (Features::IsActive(Features::Id::KeepRunning))
			MK12Hook::Hooks::SetKeepRunning(true);
	}

	void __fastcall FocusLostPauseProxy(void* mode)
	{
		if (!Features::IsActive(Features::Id::KeepRunning))
		{
			MK12::FocusLostPause(mode);
			return;
		}

		uint8_t notPaused = 0;
		if (MK12Hook::Hooks::focusLostFlag)
			GamePatcher->WriteTransient(MK12Hook::Hooks::focusLostFlag, &notPaused, sizeof(notPaused), "FocusLostPaused");
	}
}

namespace MK12Hook::Hooks {

	constexpr int FAST_BOOT_FULL = 2;

	bool FastBootHooks()
	{
		printf("\n==FastBootHooks==\n");
		int hooked = 0;
		hooked += GamePatcher->ProxyByPattern(SettingsMgr->pBootWaitFirst, "BootWaitFirst", 3,
			MK12Hook::Proxies::BootScreenWaitProxy, &MK12::BootScreenWait, PATCH_CALL);
		hooked += GamePatcher->ProxyByPattern(SettingsMgr->pBootWaitSecond, "BootWaitSecond", 5,
			MK12Hook::Proxies::BootScreenWaitProxy, &MK12::BootScreenWait, PATCH_CALL);
		hooked += GamePatcher->ProxyByPattern(SettingsMgr->pBootWaitThird, "BootWaitThird", 5,
			MK12Hook::Proxies::BootScreenWaitProxy, &MK12::BootScreenWait, PATCH_CALL);
		int wanted = 3;

		if (Features::StartupMode(Features::Id::FastBoot) == FAST_BOOT_FULL)
		{
			wanted += 2;
			hooked += GamePatcher->ProxyByPattern(SettingsMgr->pBootStudioLogos, "BootStudioLogos", 38,
				MK12Hook::Proxies::StudioLogosProxy, &MK12::PlayMovie, PATCH_CALL);
			hooked += GamePatcher->ProxyByPattern(SettingsMgr->pBootMovieSkip, "BootMovieSkip", 44,
				MK12Hook::Proxies::SkipBootMovieProxy, &MK12::CommandLineParam, PATCH_CALL);
		}

		if (hooked)
			printfSuccess("Fast Boot On (%d/%d)", hooked, wanted);
		else
			printfError("Fast Boot not working!");

		return hooked > 0;
	}

	bool FloydFightHooks()
	{
		printf("\n==FloydFightHooks==\n");
		int hooked = GamePatcher->ProxyByPattern(SettingsMgr->pFloydLevel, "FloydLevel", 11,
			MK12Hook::Proxies::FloydSetLevelProxy, &MK12::FloydSetLevel, PATCH_CALL);
		hooked += GamePatcher->ProxyByPattern(SettingsMgr->pFloydLevelSession, "FloydLevelSession", 11,
			MK12Hook::Proxies::FloydSetLevelProxy, &MK12::FloydSetLevel, PATCH_CALL);
		if (hooked < 2)
		{
			printfError("Floyd Fight: Floyd's level hooks not found");
			return false;
		}

		uint64_t patAddr = GamePatcher->ResolvePattern(SettingsMgr->pFloydRetries, "FloydRetries");

		uint8_t* getter = nullptr;

		if (patAddr)
		{
			void** vTable = (void**)ProcessPatch::ResolveDestination(patAddr + 0x16, 3, 7, 4);
			if (vTable)
				getter = (uint8_t*)vTable[7];
		}

		if (!getter || getter[0] != 0x8B || getter[1] != 0x05 || getter[6] != 0xC3)
		{
			printfError("Floyd Fight: the retry limit wasn't found");
			return false;
		}

		FloydFight::SetRetryLimit((uint32_t*)ProcessPatch::ResolveDestination((uint64_t)getter, 2, 6, 4));
		printfSuccess("Floyd Fight On");
		return true;
	}

	bool ResolveFightFunctions()
	{
		if (MK12::GetCurrentMission && MK12::GetTeam && MK12::GetTeamDefinitions)
			return true;

		uint64_t patAddr = GamePatcher->ResolvePattern(SettingsMgr->pGetCurrentMission, "GetCurrentMission");
		if (patAddr)
			MK12::GetCurrentMission = (MK12::GetCurrentMissionType*)ProcessPatch::ResolveDestination(patAddr);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pGetTeam, "GetTeam");
		if (patAddr)
			MK12::GetTeam = (MK12::GetTeamType*)ProcessPatch::ResolveDestination(patAddr);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pGetTeamDefinitions, "GetTeamDefinitions");
		if (patAddr)
			MK12::GetTeamDefinitions = (MK12::GetTeamDefinitionsType*)ProcessPatch::ResolveDestination(patAddr);

		return MK12::GetCurrentMission && MK12::GetTeam && MK12::GetTeamDefinitions;
	}

	constexpr int MAX_FIGHT_STARTUP_VIRTUALS = 256;

	bool FightStartupEvents()
	{
		static int hooked = -1;
		if (hooked >= 0)
			return hooked == 1;

		bool isDirect = GamePatcher->ProxyByPattern(SettingsMgr->pFightStartupCall, "FightStartupCall", 3,
			MK12Hook::Proxies::FightStartupProxy, &MK12::FightStartup, PATCH_CALL);
		isDirect = GamePatcher->ProxyByPattern(SettingsMgr->pFightStartupCallCpu, "FightStartupCallCpu", 13,
					   MK12Hook::Proxies::FightStartupProxy, &MK12::FightStartup, PATCH_CALL)
		          && isDirect;

		void** slots[MAX_FIGHT_STARTUP_VIRTUALS];
		int found = 0;

		if (MK12::FightStartup)
			found = MK12::FindVirtuals((void*)MK12::FightStartup, slots, MAX_FIGHT_STARTUP_VIRTUALS);

		int virtuals = 0;
		for (int i = 0; i < found; i++)
			virtuals += GamePatcher->WritePointer(slots[i], (void*)MK12Hook::Proxies::FightStartupProxy, "FightStartupVirtual");

		if (SettingsMgr->ShouldLog(Log::Verbose))
			printf("Fight start: %s calls and %d mode tables go through %s\n", isDirect ? "both direct" : "not all direct", virtuals, HookInfo.szName);

		hooked = isDirect && virtuals > 0;
		return hooked == 1;
	}

	void FightStarting()
	{
		Events::Notify(Events::Id::FightStart);
	}

	void AnnouncerFightStart(void*)
	{
		if (Features::IsHooked(Features::Id::Announcer))
			Announcer::OnFightStartup();
	}

	bool AnnouncerHooks()
	{
		printf("\n==AnnouncerHooks==\n");
		uint64_t patAddr;
		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pApplyAnnouncer, "ApplyAnnouncer");
		if (patAddr)
			MK12::ApplyAnnouncer = (MK12::ApplyAnnouncerType*)ProcessPatch::ResolveDestination(patAddr + 9);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pEngineNameConstruct, "EngineNameConstruct");
		if (patAddr)
			MK12::EngineNameConstruct = (MK12::EngineNameConstructType*)ProcessPatch::ResolveDestination(patAddr + 12);

		if (!MK12::ApplyAnnouncer || !MK12::EngineNameConstruct
		   || !GamePatcher->ProxyByPattern(SettingsMgr->pAnnouncerMenuApply, "AnnouncerMenuApply", 26,
				MK12Hook::Proxies::AnnouncerMenuApplyProxy, &MK12::AnnouncerSetter, PATCH_JUMP)
		)
		{
			printfError("Announcer Override not working!");
			return false;
		}

		if (!GamePatcher->ProxyByPattern(SettingsMgr->pAnnouncerReroll, "AnnouncerReroll", 9,
				MK12Hook::Proxies::AnnouncerRerollProxy, &MK12::AnnouncerReroll, PATCH_CALL)
		)
			printfWarning("Announcer Override: ladder fights may re-roll a random announcer");

		if (!ResolveFightFunctions())
			printfWarning("Announcer Override: AUTO uses your own setting");
		else if (!FightStartupEvents())
			printfWarning("Announcer Override: AUTO only works with MK1Hook");

		Events::Add(Events::Id::FightStart, (void*)AnnouncerFightStart, nullptr, Events::Priority::Default);
		printfSuccess("Announcer Override On");
		return true;
	}

	bool ExtractFightMetadataFromSecretFightSetupStage()
	{
		printf("\n==ExtractFightMetadataFromSecretFightSetupStage==\n");

		uint64_t patAddr = GamePatcher->ResolvePattern(SettingsMgr->pSecretFightCondPat, "SecretFightConditionSetup");
		if (!patAddr)
			return false;

		MK12::KlassicTowerSecretFightDataOffset = 0x80;

		GamePatcher->ProxyCallAt(patAddr + 77, MK12Hook::Proxies::SetupSecretFightConditionsProxy, &MK12::SetupSecretFightConditions, PATCH_JUMP, "SecretFightConditionSetup");
		printfSuccess("SecretFightConditionSetup Proxied");

		return true;
	}

};

namespace HookMetadata {
	HHOOK KeyboardProcHook = nullptr;
	HMODULE CurrentDllModule = NULL;
	HANDLE Console = NULL;
};