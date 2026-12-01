#include "Fight.h"

#include "mk12.h"
#include <Windows.h>

namespace Fight {
	constexpr uint32_t MISSION_GAME_INFO		= 0x60;
	// related -> https://github.com/ermaccer/MK1Hook/blob/458e7cade73f4f559842bf33582cb802d47830b4/MK1Hook/mk/FightingTeamDefinition.cpp#L48

	char* TeamFighter(void* gameInfo, int32_t team)
	{
		__try
		{
			char* teamInfo = (char*)MK12::GetTeam(gameInfo, team);
			if (!teamInfo)
				return nullptr;

			char* definitions = (char*)MK12::GetTeamDefinitions(teamInfo);
			if (!definitions)
				return nullptr;

			if (definitions == teamInfo + TEAM_KAMEO_COMPOSITION || definitions == teamInfo + TEAM_TAG_COMPOSITION
			   || definitions == teamInfo + TEAM_SINGLE_COMPOSITION
			)
				return definitions + COMPOSITION_FIRST;

			if (*(int32_t*)(definitions + COMPOSITION_FIRST + 8) > 0)
				return *(char**)(definitions + COMPOSITION_FIRST);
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
			char* mission = (char*)MK12::GetCurrentMission(nullptr);
			if (mission && *(char**)(mission + MISSION_GAME_INFO))
				return *(void**)(*(char**)(mission + MISSION_GAME_INFO) + 0x10);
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
}
