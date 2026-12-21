#pragma once
#include <cstdint>

namespace Fight {
	//constexpr uint32_t FIGHTER_NAME					= 0xE0;
	//constexpr uint32_t FIGHTER_AI					= 0x118;

	//constexpr uint32_t TEAM_KAMEO_COMPOSITION		= 0x90;
	//constexpr uint32_t TEAM_TAG_COMPOSITION			= 0x410;
	//constexpr uint32_t TEAM_ENDURANCE_COMPOSITION	= 0x8B8;
	//constexpr uint32_t TEAM_SINGLE_COMPOSITION		= 0x8D0;
	//constexpr uint32_t COMPOSITION_FIRST			= 0x08;

	typedef bool (FighterVisitor)(int32_t team, char* fighter, void* context);

	bool ForEachFighter(FighterVisitor* visit, void* context);

	void Starting();
	bool ResolveFunctions();
	bool ReadLayout();
	bool HookStart();
}
// Related -> https://github.com/ermaccer/MK1Hook/blob/458e7cade73f4f559842bf33582cb802d47830b4/MK1Hook/mk/FightingTeamDefinition.cpp#L48
// Refer to ermaccer's code for the actual fight flow. This codebase does not document the flow.
