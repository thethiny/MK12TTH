#include "Fight.h"

#include "mk12.h"
#include <Windows.h>

namespace Fight {
	constexpr uint32_t MISSION_GAME_INFO		= 0x60;
	// related -> https://github.com/ermaccer/MK1Hook/blob/458e7cade73f4f559842bf33582cb802d47830b4/MK1Hook/mk/FightingTeamDefinition.cpp#L48

	char* TeamFighter(void* GameInfo, int32_t Team)
	{
		__try
		{
			char* TeamInfo = (char*)MK12::GetTeam(GameInfo, Team);
			char* Definitions = TeamInfo ? (char*)MK12::GetTeamDefinitions(TeamInfo) : nullptr;
			if (!Definitions)
				return nullptr;

			if (Definitions == TeamInfo + TEAM_KAMEO_COMPOSITION || Definitions == TeamInfo + TEAM_TAG_COMPOSITION
				|| Definitions == TeamInfo + TEAM_SINGLE_COMPOSITION)
				return Definitions + COMPOSITION_FIRST;

			if (*(int32_t*)(Definitions + COMPOSITION_FIRST + 8) > 0)
				return *(char**)(Definitions + COMPOSITION_FIRST);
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
			char* Mission = (char*)MK12::GetCurrentMission(nullptr);
			if (Mission && *(char**)(Mission + MISSION_GAME_INFO))
				return *(void**)(*(char**)(Mission + MISSION_GAME_INFO) + 0x10);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
		}
		return nullptr;
	}

	bool ForEachFighter(FighterVisitor* Visit, void* Context)
	{
		if (!MK12::GetCurrentMission || !MK12::GetTeam || !MK12::GetTeamDefinitions)
			return false;

		void* GameInfo = CurrentGameInfo();
		if (!GameInfo)
			return false;

		for (int32_t Team = 0; Team < 2; Team++)
		{
			char* Fighter = TeamFighter(GameInfo, Team);
			if (Fighter && !Visit(Team, Fighter, Context))
				break;
		}

		return true;
	}
}
