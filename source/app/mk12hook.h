#pragma once
#include "../sdk/game/mk12.h"
#include "../sdk/game/mkutils.h"
#include "../utils/Trampoline.h"
#include "includes.h"
#include <fstream>
#include <unordered_map>

namespace MK12Hook {
	namespace Proxies {
		wchar_t**								__fastcall	OverrideGameEndpoint(MK12::JSONEndpointValue, wchar_t**);
		MK12::FKlassicLadderSecretFightData*	__fastcall	SetupSecretFightConditionsProxy(MK12::FKlassicLadderSecretFightData*);
		MK12::TArray<uint32_t>*					__fastcall	GenerateFloydCluesFromHashProxy(MK12::TArray<uint32_t>* ArrayLocation, uint64_t ShuffleSeed, uint64_t unk, uint64_t unk2);
		uint32_t								__fastcall	CustomCityHashProxy(wchar_t** StringToHash);
		uint32_t								__fastcall	TacoCityHashProxy(wchar_t** stringToHash);
		__int64									__fastcall	TacoScheduleProxy(MK12::UTacoTowerSchedule* schedule, int64_t nowTicks);
		wchar_t*								__fastcall	MKWScanfProxyForCrypto(wchar_t* ResultString, const wchar_t* Format, ...);
		uint64_t*								__fastcall	GetUnboundPakSigningKeysDelegate();
		__int64									__fastcall	CurlSetOptProxy(__int64 handle, __int64 option, __int64 value);
		__int64									__fastcall	CurlMultiAddHandleProxy(__int64 multiHandle, __int64 easyHandle);
		__int64									__fastcall	CurlMultiInfoReadProxy(__int64 multiHandle, __int64* msgsInQueue);
		__int64									__fastcall	FrameTickProxy();
		bool									__fastcall	PlayerInputPressedProxy(void* player, int32_t input, MK12::FString* id, uint32_t flags);
		void									__fastcall	PlayerInputUpdateProxy(MK12::FPlayerInput* input, void* sample);
		__int64									__fastcall	SettingsBuildTabsProxy(MK12::USettingsScreen* screen, bool isOnline);
		void									__fastcall	SettingsCopyTabsProxy(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB);
		MK12::FText*							__fastcall	FindTextProxy(MK12::FText* out, const wchar_t* table, const wchar_t* key);
		MK12::FString*							__fastcall	SettingsVersionTextProxy();
		__int64									__fastcall	FooterBuildProxy(MK12::USettingsScreen* screen, MK12::TArray<MK12::FText>* labels, void* focusedRow, bool narrate, MK12::TArray<uint8_t>* bits);
		void									__fastcall	SettingsRunProxy(void* screen, void* player, int64_t mode);
		void									__fastcall	PauseCollectEntriesProxy(void* source, void* player, MK12::TArray<MK12::FPauseEntry>* out);
		void									__fastcall	PausePanelPageSetupProxy(MK12::USettingsScreen* screen, void* player, int64_t mode);
		void									__fastcall	MainMenuCopyTabsProxy(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB);
		__int64									__fastcall	PakMountProxy(void* pakPlatformFile, const wchar_t* pakFilename, uint32_t pakOrder, const wchar_t* mountPath, bool loadIndex);
		MK12::FText*							__fastcall	FindTextPlatformProxy(MK12::FText* out, const wchar_t* table, const wchar_t* key);
		bool									__fastcall	AttractModeIdleProxy(void* modeManager, void* modeClass);
		char									__fastcall	TowersSetupProxy(void* tacoSchedule);
		bool									__fastcall	BootScreenWaitProxy(int32_t firstBootFrames, int32_t frames, int32_t counter);
		bool									__fastcall	StudioLogosProxy(const wchar_t* name, int32_t A, int32_t B, int32_t C, int32_t D, void* out);
		bool									__fastcall	SkipBootMovieProxy(const wchar_t* commandLine, const wchar_t* param);
		__int64									__fastcall	AnnouncerRerollProxy(void* audioSettings);
		__int64*								__fastcall	FightStartupProxy(void* mode);
		void									__fastcall	PauseCloseProxy(void* pause);
		uint8_t*								__fastcall	FloydSetLevelProxy(uint8_t* AI, uint8_t level);
		void									__fastcall	ConfigInitProxy();
		__int64									__fastcall	AnnouncerMenuApplyProxy(void* audioSettings, MK12::FString* itemId);
		void									__fastcall	FocusLostStepProxy();
		void									__fastcall	FocusLostPauseProxy(void* mode);
	};

	namespace Hooks {
		bool DisablePakSigning();
		bool UNameTableGetter();
		bool NameTableHooks();
		bool StringSwapHooks();
		bool OverrideGameEndpointsData();
		bool PrivateServerHooks();
		bool ExtractFightMetadataFromSecretFightSetupStage();
		bool ProfileGetterHooks();
		bool ResolveVersionFunctions();
		bool FloydTrackingHooks();
		bool FloydTowerAlertHooks();
		bool KeepRunningHooks();
		void SetKeepRunning(bool isOn);
		bool FastBootHooks();
		bool AnnouncerHooks();
		bool FloydFightHooks();
		bool EngineConfigHooks();
		bool PatchCurl();
		bool GameStateHooks();
		bool GameMessageBoxHooks();
		bool ModSettingsHooks();
		bool PakModsHooks();
		bool AttractModeHooks();
		bool ResolveFightFunctions();
		bool FightStartupEvents();
		void FightStarting();
	};

	namespace Mods {
		int StringSwaps();
	}
}

namespace HookMetadata {

	typedef std::unordered_map<std::string, bool> ActiveMods;

	struct LibMapsStruct {
		LibFuncStruct ModLoader;
		LibFuncStruct AntiCheatEngine;
		LibFuncStruct CurlSetOpt;
		LibFuncStruct CurlPerform;
	};

	struct CheatsStruct {
		// Pointers
		uint64_t* lpMercy;
		uint64_t* lpGround;
		uint64_t* lpBrut;
		uint64_t* lpBrutB;
		uint64_t* lpMeteor;
		uint64_t* lpDizzy;
		uint64_t* lpFatality;
		uint64_t* lpFatCombo;
		uint64_t* lpNoBlock;
		uint64_t* lpFatalBlow;

		// Flags
		bool bMercy				= false;
		bool bGround			= false;
		bool bBrut				= false;
		bool bBrutB				= false;
		bool bMeteor			= false;
		bool bDizzy				= false;
		bool bFatality			= false;
		bool bFatCombo			= false;
		bool bNoBlock			= false;
		bool bFatalBlow			= false;
	};

	struct UserKeysStruct {
		PyString szPlatform = "";
		PyString szPlatformTicket = "";
		PyString szAccessToken = "";
	};

	class SwapTable {
	private:
		std::unordered_map<std::string, MK12::FName*> FMap;

	public:
		void insert(const char* k, const char* v)
		{
			FMap[k] = MK12::FName::FromStr(v);
		}
		void insert(const char* k, MK12::FName* v)
		{
			FMap[k] = v;
		}
		void remove(const char* k)
		{
			if (has(k))
				FMap.erase(k);
		}
		bool has(const char* k)
		{
			auto it = FMap.find(k);
			return it != FMap.end();
		}
		MK12::FName* get(const char* k)
		{
			if (has(k))
				return FMap[k];

			return nullptr;
		}
		uint64_t size() { return FMap.size(); }
	};

	struct FloydCluesInfo {
		std::vector<uint8_t> Clues;
		uint32_t UserProfileHash = 0;
		uint32_t FloydEncounters = 0;
		bool hasClues = false;
	};

	struct TacoTowerInfo {
		uint32_t UserProfileHash = 0;
	};

	struct ProfileInfo {
		wchar_t* Platform = nullptr;
		wchar_t* PlatformId = nullptr;
		wchar_t* SaveKey = nullptr;
		wchar_t* HydraId = nullptr;
		wchar_t* WBId = nullptr;
	};

	enum ServerProxyMode {
		PROXY_NONE,
		PROXY_CONFIG,
		PROXY_CURL
	};
	extern ServerProxyMode		eServerProxyMode;
	extern ActiveMods			ActiveModsMap;
	extern LibMapsStruct		sLFS;
	extern CheatsStruct			sCheatsStruct;
	extern UserKeysStruct		sUserKeys;
	extern HHOOK				KeyboardProcHook;
	extern HMODULE				CurrentDllModule;
	extern HANDLE				Console;
	extern SwapTable			FSwapTable;
	extern FloydCluesInfo		CurrentFloydInfo;
	extern TacoTowerInfo		CurrentTacoInfo;
	extern ProfileInfo			UserProfileInfo;

	bool HasResponseCapture();
};