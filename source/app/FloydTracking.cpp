#include "sdk/game/mkutils.h"
#include "FloydTracking.h"

#include "sdk/core/Features.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"
#include "mk12hook.h"
#include "FloydFight.h"
#include "FloydTower.h"
#include "AppFeatures.h"
#include "AppSettings.h"
#include <vector>

namespace FloydTracking {
	MK12UE::TArray<uint32_t>* __fastcall GenerateFloydCluesFromHashProxy(MK12UE::TArray<uint32_t>* ArrayLocation, uint64_t ShuffleSeed, uint64_t unk, uint64_t unk2)
	{
		// Use hash to create 10 challenges - Full research + code already on github
		if (!Features::IsActive(AppFeature::FloydTracking))
			return MK12::GenerateFloydCluesFromHash(ArrayLocation, ShuffleSeed, unk, unk2);

		if (SettingsMgr->ShouldLogFloyd())
			printf("Floyd Shuffle Seed is %llX\n", (uint64_t)ShuffleSeed);

		MK12UE::TArray<uint32_t>* ReturnedArrayLocation = MK12::GenerateFloydCluesFromHash(ArrayLocation, ShuffleSeed, unk, unk2);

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

			printf("Floyd Challenges are ");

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
		if (!Features::IsActive(AppFeature::FloydTracking))
			return MK12::CustomCityHash(StringToHash);

		if (StringToHash && *StringToHash)
		{
			if (SettingsMgr->ShouldLogFloyd())
				printf("StringToHash is %ls\n", *StringToHash);

			OnlineIds::Store(*StringToHash);
		}
		else
		{
			printfError("StringToHash Is Empty!\n");
		}

		uint32_t HashResult = MK12::CustomCityHash(StringToHash);

		if (SettingsMgr->ShouldLogFloyd())
			printf("HashResult is %X\n", (uint32_t)HashResult);

		return HashResult;
	}

	uint32_t __fastcall TacoCityHashProxy(wchar_t** StringToHash)
	{
		uint32_t HashResult = MK12::CustomCityHash(StringToHash);

		if (!Features::IsActive(AppFeature::FloydTracking))
			return HashResult;

		if (HashResult != HookMetadata::CurrentTacoInfo.UserProfileHash)
		{
			HookMetadata::CurrentTacoInfo.UserProfileHash = HashResult;

			if (SettingsMgr->ShouldLogFloyd())
			{
				if (StringToHash && *StringToHash)
					printf("Taco StringToHash is %ls\n", *StringToHash);
				else
					printf("Taco StringToHash is empty\n");

				printf("Taco HashResult is %X\n", HashResult);
			}

			if (!AppSettingsMgr->bFloydTowerFromGame)
				FloydTower::LogSchedule(HashResult);
		}

		return HashResult;
	}

	__int64 __fastcall TacoScheduleProxy(MK12::UTacoTowerSchedule* schedule, int64_t nowTicks)
	{
		__int64 result = MK12::UpdateTacoSchedule(schedule, nowTicks);

		if (!schedule || !Features::IsActive(AppFeature::FloydTracking))
			return result;

		MK12::FTacoTowerEntry* today = nullptr;

		for (int32_t i = 0; i < schedule->Entries.ElementsCount; i++)
		{
			MK12::FTacoTowerEntry* entry = &schedule->Entries.Data[i];
			if (!today || entry->StartTicks > today->StartTicks)
				today = entry;
		}

		int64_t start = 0, end = 0;
		if (today && Features::IsHooked(AppFeature::FloydFight) && FloydFight::MoveTowerSlot(nowTicks, today->StartTicks, today->EndTicks, start, end))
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
				printf("Taco Schedule has %d entries\n", schedule->Entries.ElementsCount);

				for (int32_t i = 0; i < schedule->Entries.ElementsCount; i++)
				{
					MK12::FTacoTowerEntry* entry = &schedule->Entries.Data[i];
					printf("\t%ls @ %ls: %lld -> %lld\n", entry->LadderName.c_str(), entry->SplineName.c_str(), entry->StartTicks, entry->EndTicks);
				}
			}

			FloydTower::LogGameSchedule();
		}

		return result;
	}

	bool Hook()
	{
		printf("\n==FloydTrackingHooks==\n");

		int HooksCtr = 0;

		int ExpectedHooksCtr = 4;
		if (AppSettingsMgr->bFloydTowerFromGame)
			ExpectedHooksCtr = 5;

		HooksCtr += GamePatcher->ProxyByPattern(AppSettingsMgr->pGetChallengesFromHash, "GetChallengesFromHash", 14,
			GenerateFloydCluesFromHashProxy, &MK12::GenerateFloydCluesFromHash, PATCH_CALL);

		HooksCtr += GamePatcher->ProxyByPattern(AppSettingsMgr->pGetFloydHashInputString, "GetFloydHashInputString", 11,
			CustomCityHashProxy, &MK12::CustomCityHash, PATCH_CALL);

		HooksCtr += GamePatcher->ProxyByPattern(AppSettingsMgr->pGetFloydHashInputString2, "GetFloydHashInputString2", 11,
			CustomCityHashProxy, &MK12::CustomCityHash, PATCH_CALL);

		HooksCtr += GamePatcher->ProxyByPattern(AppSettingsMgr->pGetTacoHashInputString, "GetTacoHashInputString", 10,
			TacoCityHashProxy, &MK12::CustomCityHash, PATCH_CALL);

		if (_stricmp(AppSettingsMgr->szFloydTowerMode.c_str(), "Game") && _stricmp(AppSettingsMgr->szFloydTowerMode.c_str(), "Calculated"))
			printfWarning("Unknown szFloydTowerMode \"%s\", using Game", AppSettingsMgr->szFloydTowerMode.c_str());

		if (AppSettingsMgr->bFloydTowerFromGame)
		{
			HooksCtr += GamePatcher->ProxyByPattern(AppSettingsMgr->pGetTacoSchedule, "GetTacoSchedule", 14,
				TacoScheduleProxy, &MK12::UpdateTacoSchedule, PATCH_CALL);
		}

		printfInfo("Floyd Tower Mode is %s", AppSettingsMgr->bFloydTowerFromGame ? "Game" : "Calculated");

		if (HooksCtr == ExpectedHooksCtr)
			printfSuccess("Floyd Tracking On");
		else if (HooksCtr)
			printfWarning("Not all Floyd Trackers functioning!");
		else
			printfError("Floyd Tracking not working!");

		return HooksCtr == ExpectedHooksCtr;
	}
}
