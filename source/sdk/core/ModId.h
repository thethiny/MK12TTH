#pragma once

// Feature ini keys (szIniKey), also the ids plugins name as feature needs. A renamed key breaks older plugins and user inis
namespace ModId {
	// SDK features
	inline constexpr const char* GAME_BUILD			= "bEnableGameBuild";
	inline constexpr const char* VERSION_INFO		= "bEnableVersionInfo";
	inline constexpr const char* GAME_STATE			= "bEnableGameState";
	inline constexpr const char* POPUPS				= "bEnableGameMessageBox";
	inline constexpr const char* FIGHT_LAYOUT		= "bEnableFightLayout";
	inline constexpr const char* MOD_LOADER			= "bEnableModLoader";
	inline constexpr const char* PAK_MODS			= "bEnablePakMods";
	inline constexpr const char* ENGINE_CONFIG		= "bModEngineConfig";
	inline constexpr const char* NAME_TABLE			= "bUNameGetter";
	inline constexpr const char* STRING_SWAP		= "bEnableStringSwap";
	inline constexpr const char* ANNOUNCER			= "bAnnouncerOverride";
	inline constexpr const char* PROFILE_GETTER		= "bEnableProfileGetter";
	inline constexpr const char* CURL				= "bPatchCurl";
	inline constexpr const char* PRIVATE_SERVER		= "bEnableServerProxy";
	inline constexpr const char* ATTRACT_MODE		= "bAttractModeSwitch";
	inline constexpr const char* KEEP_RUNNING		= "bKeepRunning";
	inline constexpr const char* FAST_BOOT			= "szFastBoot";
	inline constexpr const char* MAPPINGS			= "bWriteMappings";

	// App features
	inline constexpr const char* MOD_SETTINGS		= "bEnableModSettings";
	inline constexpr const char* FLOYD_TRACKING		= "bEnableFloydTracking";
	inline constexpr const char* FLOYD_TOWER_ALERT	= "bFloydTowerAlert";
	inline constexpr const char* FLOYD_FIGHT		= "bFloydFight";
	inline constexpr const char* FIGHT_METADATA		= "bGetFightMetadata";
	inline constexpr const char* FIGHT_METADATA_LOG	= "bSerializeSecretFights";
}
