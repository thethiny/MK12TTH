#include "mkutils.h"
#include "Fight.h"

#include "sdk/core/Events.h"
#include "sdk/core/HookInfo.h"
#include "sdk/mk1hook/sdk.h"
#include "sdk/patch/GamePatchManager.h"
#include "mk12.h"
#include <Windows.h>

namespace Fight {
	// related -> https://github.com/ermaccer/MK1Hook/blob/458e7cade73f4f559842bf33582cb802d47830b4/MK1Hook/mk/FightingTeamDefinition.cpp#L48

	char* TeamFighter(void* gameInfo, int32_t team)
	{
		__try
		{
			MK12::UFightingTeamDefinition* teamInfo = (MK12::UFightingTeamDefinition*)MK12::GetTeam(gameInfo, team);
			if (!teamInfo)
				return nullptr;

			char* definitions = (char*)MK12::GetTeamDefinitions(teamInfo);
			if (!definitions)
				return nullptr;

			//if (definitions == teamInfo + TEAM_KAMEO_COMPOSITION || definitions == teamInfo + TEAM_TAG_COMPOSITION
			//   || definitions == teamInfo + TEAM_SINGLE_COMPOSITION
			//)
			//	return definitions + COMPOSITION_FIRST;
			if (definitions == (char*)&teamInfo->mKameoTeamComposition)
				return (char*)&teamInfo->mKameoTeamComposition.mMainCharacter;

			if (definitions == (char*)&teamInfo->mTagTeamComposition)
				return (char*)&teamInfo->mTagTeamComposition.mInitialCharacter;

			if (definitions == (char*)&teamInfo->mSingleCharacterTeamComposition)
				return (char*)&teamInfo->mSingleCharacterTeamComposition.mCharacter;

			//if (*(int32_t*)(definitions + COMPOSITION_FIRST + 8) > 0)
			//	return *(char**)(definitions + COMPOSITION_FIRST);
			MK12::FEnduranceTeamCompositionV2* endurance = (MK12::FEnduranceTeamCompositionV2*)definitions;
			if (endurance->mMainCharacters.ElementsCount > 0)
				return (char*)endurance->mMainCharacters.Data;
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
		}
		return nullptr;
	}

	void* CurrentGameInfo()
	{
		__try
		{
			void* mission = MK12::GetCurrentMission(nullptr);
			if (mission)
				return MK12::GetMissionGameInfo(mission);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
		}
		return nullptr;
	}

	bool ForEachFighter(FighterVisitor* visit, void* context)
	{
		if (!MK12::GetCurrentMission || !MK12::GetTeam || !MK12::GetTeamDefinitions)
			return false;

		void* gameInfo = CurrentGameInfo();
		if (!gameInfo)
			return false;

		for (int32_t team = 0; team < 2; team++)
		{
			char* fighter = TeamFighter(gameInfo, team);
			if (fighter && !visit(team, fighter, context))
				break;
		}

		return true;
	}

	void Starting()
	{
		Events::Notify(Events::Id::FightStart);
	}

	__int64* __fastcall FightStartupProxy(void* mode)
	{
		if (!MK12HOOKSDK::IsOK())
			Starting();

		return MK12::FightStartup(mode);
	}

	bool ResolveFunctions()
	{
		if (MK12::GetCurrentMission && MK12::GetMissionGameInfo && MK12::GetTeam && MK12::GetTeamDefinitions)
			return true;

		uint64_t patAddr = GamePatcher->ResolvePattern(PatternsMgr->pGetCurrentMission, "GetCurrentMission");
		if (patAddr)
		{
			MK12::GetCurrentMission = (MK12::GetCurrentMissionType*)ProcessPatch::ResolveDestination(patAddr);
			MK12::GetMissionGameInfo = (MK12::GetMissionGameInfoType*)ProcessPatch::ResolveDestination(patAddr + 8); // [[mission+60h]+10h]
		}

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pGetTeam, "GetTeam");
		if (patAddr)
			MK12::GetTeam = (MK12::GetTeamType*)ProcessPatch::ResolveDestination(patAddr);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pGetTeamDefinitions, "GetTeamDefinitions");
		if (patAddr)
			MK12::GetTeamDefinitions = (MK12::GetTeamDefinitionsType*)ProcessPatch::ResolveDestination(patAddr);

		return MK12::GetCurrentMission && MK12::GetMissionGameInfo && MK12::GetTeam && MK12::GetTeamDefinitions;
	}

	bool ReadLayout()
	{
		printf("\n==FightLayout==\n");
		if (!ResolveFunctions())
		{
			printfError("[Fight Layout]::fighters not found");
			return false;
		}

		printfSuccess("Fight Layout On");
		return true;
	}

	constexpr int MAX_FIGHT_STARTUP_VIRTUALS = 256;

	bool HookStart()
	{
		static int hooked = -1;
		if (hooked >= 0)
			return hooked == 1;

		bool isPlayer = GamePatcher->ProxyByPattern(PatternsMgr->pFightStartupCall, "FightStartupCall", 3,
			FightStartupProxy, &MK12::FightStartup, PATCH_CALL);
		bool isCpu = GamePatcher->ProxyByPattern(PatternsMgr->pFightStartupCallCpu, "FightStartupCallCpu", 13,
			FightStartupProxy, &MK12::FightStartup, PATCH_CALL);

		void** slots[MAX_FIGHT_STARTUP_VIRTUALS];
		int found = 0;

		if (MK12::FightStartup)
			found = MK12::FindVirtuals((void*)MK12::FightStartup, slots, MAX_FIGHT_STARTUP_VIRTUALS);

		int virtuals = 0;
		for (int i = 0; i < found; i++)
			virtuals += GamePatcher->WritePointer(slots[i], (void*)FightStartupProxy, "FightStartupVirtual");

		if (SettingsMgr->ShouldLog(Log::Verbose))
			printf("[Fight]::player call %d, cpu call %d, %d mode tables\n", isPlayer, isCpu, virtuals);

		hooked = isPlayer && isCpu && virtuals > 0;
		return hooked == 1;
	}
}
