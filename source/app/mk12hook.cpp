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

HookMetadata::ServerProxyMode		HookMetadata::eServerProxyMode = HookMetadata::PROXY_NONE;
HookMetadata::ActiveMods			HookMetadata::ActiveModsMap;
HookMetadata::CheatsStruct			HookMetadata::sCheatsStruct;
HookMetadata::LibMapsStruct			HookMetadata::sLFS;
HookMetadata::UserKeysStruct		HookMetadata::sUserKeys;
HookMetadata::SwapTable				HookMetadata::FSwapTable;
HookMetadata::FloydCluesInfo		HookMetadata::CurrentFloydInfo;
HookMetadata::TacoTowerInfo			HookMetadata::CurrentTacoInfo;
HookMetadata::ProfileInfo			HookMetadata::UserProfileInfo;

bool HookMetadata::HasResponseCapture()
{
	if (!ActiveModsMap.count("bCurlResponseCapture"))
		return false;

	return ActiveModsMap["bCurlResponseCapture"];
}

namespace CurlOpt {
	constexpr __int64 URL = 10002;
	constexpr __int64 HEADERDATA = 10029;
	constexpr __int64 PRIVATE = 10103;
}

namespace MK12Hook::Proxies {

	wchar_t** __fastcall OverrideGameEndpoint(MK12::JSONEndpointValue obj, wchar_t** EndpointAddress)
	{
		static wchar_t* cachedServerUrl = nullptr;
		static int cachedServerLen = 0;

		if (Features::IsInstalled(Features::Id::PrivateServer) && !SettingsMgr->szServerUrl.empty())
		{
			if (!cachedServerUrl)
			{
				CPPython::string ServerUrl = SettingsMgr->szServerUrl;
				ServerUrl = ServerUrl.strip("/");

#pragma warning(push)
#pragma warning(disable: 4267)
				int StringLength = (ServerUrl.size() + 1) * 2;

				std::wstring wServerUrl = std::wstring(ServerUrl.begin(), ServerUrl.end());

				cachedServerUrl = new wchar_t[StringLength];
				memcpy(cachedServerUrl, wServerUrl.c_str(), StringLength);
				cachedServerLen = ServerUrl.size() + 1;
#pragma warning(pop)

				wprintf(L"Replacing endpoint with \"%s\"!\n", wServerUrl.c_str());
			}

			obj.ValuePointer = cachedServerUrl;
			obj.ValueLength = cachedServerLen;
			obj.ValueLength8BAligned = (obj.ValueLength + 7) & (~7);

			MK12::GetEndpointKeyValue(obj, EndpointAddress);
			return &obj.ValuePointer;
		}

		return MK12::GetEndpointKeyValue(obj, EndpointAddress);
	}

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
		if (today && Features::IsInstalled(Features::Id::FloydFight) && FloydFight::MoveTowerSlot(nowTicks, today->StartTicks, today->EndTicks, start, end))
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

	bool __fastcall PlayerInputPressedProxy(void* player, int32_t input, MK12::FString* id, uint32_t flags)
	{
		const SdkHandlerList* handlers = Events::List(Events::Id::InputPressed);
		for (int32_t i = 0; i < handlers->count; i++)
		{
			int answer = ((SdkInputPressedType*)handlers->items[i].function)(player, input, id, flags, handlers->items[i].context);
			if (answer != SDK_PASS)
				return answer != 0;
		}

		return MK12::PlayerInputPressed(player, input, id, flags);
	}

	void __fastcall PlayerInputUpdateProxy(MK12::FPlayerInput* input, void* sample)
	{
		MK12::PlayerInputUpdate(input, sample);

		const SdkHandlerList* handlers = Events::List(Events::Id::InputUpdate);
		for (int32_t i = 0; i < handlers->count; i++)
		{
			if (((SdkInputUpdateType*)handlers->items[i].function)(input, handlers->items[i].context))
				break;
		}
	}

	__int64 __fastcall FrameTickProxy()
	{
		__int64 result = MK12::FrameTick();
		Events::Notify(Events::Id::FrameTick);
		return result;
	}

	__int64 __fastcall SettingsBuildTabsProxy(MK12::USettingsScreen* screen, bool isOnline)
	{
		ModSettings::OnPagesBuilt(screen);
		return MK12::SettingsBuildTabs(screen, isOnline);
	}

	void __fastcall SettingsCopyTabsProxy(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB)
	{
		ModSettings::CopyTabs(out, tabs, count, extraA, extraB);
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

	void __fastcall ConfigInitProxy()
	{
		MK12::InitializeConfigSystem();
		Events::Notify(Events::Id::ConfigLoaded);
	}

	uint8_t* __fastcall FloydSetLevelProxy(uint8_t* AI, uint8_t level)
	{
		uint8_t ours = 0;
		if (!FloydFight::OverrideLevel(level, ours))
			return MK12::FloydSetLevel(AI, level);

		return MK12::FloydSetLevel(AI, ours);
	}

	void __fastcall PauseCloseProxy(void* pause)
	{
		PauseMenu::OnPauseClosed(pause);
		MK12::PauseClose(pause);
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

	void __fastcall SettingsRunProxy(void* screen, void* player, int64_t mode)
	{
		ModSettings::OnScreenOpened();
		MK12::SettingsRun(screen, player, mode);
		ModSettings::OnScreenClosed();
	}

	void __fastcall PauseCollectEntriesProxy(void* source, void* player, MK12::TArray<MK12::FPauseEntry>* out)
	{
		MK12::PauseCollectEntries(source, player, out);
		PauseMenu::OnEntriesCollected(out);
	}

	void __fastcall PausePanelPageSetupProxy(MK12::USettingsScreen* screen, void* player, int64_t mode)
	{
		MK12::PausePanelPageSetup(screen, player, mode);
		PauseMenu::OnPanelSetUp(screen, player, mode);
	}

	__int64 __fastcall FooterBuildProxy(MK12::USettingsScreen* screen, MK12::TArray<MK12::FText>* labels, void* focusedRow, bool narrate, MK12::TArray<uint8_t>* bits)
	{
		__int64 result = MK12::FooterBuild(screen, labels, focusedRow, narrate, bits);

		if (!narrate)
			ModSettings::OnFooterBuilt(screen, labels, focusedRow, bits);

		return result;
	}

	MK12::FString* __fastcall SettingsVersionTextProxy()
	{
		return ModSettings::VersionText(MK12::SettingsVersionText());
	}

	void __fastcall MainMenuCopyTabsProxy(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB)
	{
		MainMenu::CopyTabs(out, tabs, count, extraA, extraB);
	}

	__int64 __fastcall PakMountProxy(void* pakPlatformFile, const wchar_t* pakFilename, uint32_t pakOrder, const wchar_t* mountPath, bool loadIndex)
	{
		PakMods::MountOurs(pakPlatformFile, MK12::PakMount);

		const SdkHandlerList* skips = Events::List(Events::Id::MountSkip);
		for (int32_t i = 0; i < skips->count; i++)
		{
			if (((SdkMountSkipType*)skips->items[i].function)(pakFilename, skips->items[i].context))
				return false;
		}

		return MK12::PakMount(pakPlatformFile, pakFilename, pakOrder, mountPath, loadIndex);
	}

	bool FindHandlerText(MK12::FText* out, const wchar_t* table, const wchar_t* key)
	{
		const SdkHandlerList* handlers = Events::List(Events::Id::FindText);
		for (int32_t i = 0; i < handlers->count; i++)
		{
			if (((SdkFindTextType*)handlers->items[i].function)(out, table, key, handlers->items[i].context))
				return true;
		}

		return false;
	}

	MK12::FText* __fastcall FindTextProxy(MK12::FText* out, const wchar_t* table, const wchar_t* key)
	{
		if (FindHandlerText(out, table, key))
			return out;

		return MK12::FindText(out, table, key);
	}

	MK12::FText* __fastcall FindTextPlatformProxy(MK12::FText* out, const wchar_t* table, const wchar_t* key)
	{
		if (FindHandlerText(out, table, key))
			return out;

		return MK12::FindTextPlatform(out, table, key);
	}

	uint64_t* __fastcall GetUnboundPakSigningKeysDelegate()
	{
		static uint64_t unboundDelegate[4] = {};
		return unboundDelegate;
	}

	bool SafeWcsCmp(const wchar_t* a, const wchar_t* b)
	{
		if (!a && !b)
			return true;

		if (!a || !b)
			return false;

		return wcscmp(a, b) == 0;
	}

	wchar_t* MKWScanfProxyForCrypto(wchar_t* ResultString, const wchar_t* Format, ...)
	{
		va_list args;
		va_start(args, Format);

		wchar_t* arg0 = va_arg(args, wchar_t*);

		wchar_t* arg1 = va_arg(args, wchar_t*);

		wchar_t* arg2 = va_arg(args, wchar_t*);

		va_end(args);

		if (!Features::IsActive(Features::Id::ProfileGetter))
			return MK12::MKWScanf(ResultString, Format, arg0, arg1, arg2);

		auto SafeStringCopy = [](const wchar_t* src) -> wchar_t* {
			if (!src)
				return nullptr;

			size_t len = wcslen(src) + 1;
			wchar_t* copy = new wchar_t[len];
			wcscpy(copy, src);
			return copy;
		};

		if (!SafeWcsCmp(HookMetadata::UserProfileInfo.Platform, arg0) || !SafeWcsCmp(HookMetadata::UserProfileInfo.PlatformId, arg1) || !SafeWcsCmp(HookMetadata::UserProfileInfo.SaveKey, arg2))
		{
			delete[] HookMetadata::UserProfileInfo.Platform;
			delete[] HookMetadata::UserProfileInfo.PlatformId;
			delete[] HookMetadata::UserProfileInfo.SaveKey;

			HookMetadata::UserProfileInfo.Platform = SafeStringCopy(arg0);
			HookMetadata::UserProfileInfo.PlatformId = SafeStringCopy(arg1);
			HookMetadata::UserProfileInfo.SaveKey = SafeStringCopy(arg2);

			if (SettingsMgr->ShouldLogProfile())
				printf("Stored Profile Info:\nPlatform: %ws\nPlatformId: %ws\nSaveKey: %ws\n", arg0, arg1, arg2);
		}

		// Now call real function with full argsCopy
		return MK12::MKWScanf(ResultString, Format, arg0, arg1, arg2);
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

	static std::unordered_map<__int64, std::string> CurlHandleUrls;
	static std::unordered_map<__int64, MK12::CURL::HTTPRequestWrapper*> CurlHandleStructs;

	static bool curlSawRequest = false;
	static bool curlSawResponse = false;

	void CurlCleanupIfDone()
	{
		if (curlSawRequest && (!HookMetadata::HasResponseCapture() || curlSawResponse))
		{
			CurlHandleUrls.clear();
			CurlHandleStructs.clear();
		}
	}

	__int64 __fastcall CurlSetOptProxy(__int64 handle, __int64 option, __int64 value)
	{
		if (!Features::IsActive(Features::Id::Curl))
			return MK12::CurlSetOpt(handle, option, value);

		if (option == CurlOpt::URL && value)
		{
			CurlHandleUrls[handle] = (const char*)value;

			if (SettingsMgr->ShouldFlood(SettingsMgr->Floods.bCurl))
				printf("[CURL] URL: %s\n", (const char*)value);
		}
		else
		{
			if ((option == CurlOpt::HEADERDATA || option == CurlOpt::PRIVATE) && value)
				CurlHandleStructs[handle] = (MK12::CURL::HTTPRequestWrapper*)value;

			if (SettingsMgr->ShouldFlood(SettingsMgr->Floods.bCurl))
				printf("[CURL] setopt handle=%p option=%lld value=%p\n", (void*)handle, option, (void*)value);
		}

		return MK12::CurlSetOpt(handle, option, value);
	}

	void ParseAccessRequest(MK12::CURL::HTTPRequestWrapper* wrapper)
	{
		char* data = nullptr;
		int32_t size = 0;

		if (!wrapper->GetRequestBody(&data, &size))
			return;

		int32_t cursor = 0;
		if (!AGBinary::FindKey(data, size, cursor, "auth"))
			return;

		int32_t count = AGBinary::EnterMap(data, size, cursor);
		if (count < 0)
			return;

		for (int32_t i = 0; i < count; i++)
		{
			std::string key = AGBinary::ReadString(data, size, cursor);
			if (key == "fail_on_missing")
			{
				AGBinary::Skip(data, size, cursor);
				continue;
			}

			if (!key.empty())
			{
				std::string ticket = AGBinary::ReadString(data, size, cursor);
				if (!ticket.empty())
				{
					HookMetadata::sUserKeys.szPlatform = key;
					HookMetadata::sUserKeys.szPlatformTicket = ticket;
					printfSuccess("Platform: %s, ticket captured (%zu chars)", key.c_str(), ticket.size());

					if (SettingsMgr->ShouldLog(Log::Verbose))
						printf("Stored Auth Info:\nPlatform: %s\nTicket: %s\n", key.c_str(), ticket.c_str());

					CurlCleanupIfDone();
					return;
				}
			}

			AGBinary::Skip(data, size, cursor);
		}

		printfWarning("ParseAccessRequest: failed to extract platform ticket from %d bytes", size);
	}

	void ParseAccessResponse(MK12::CURL::HTTPRequestWrapper* wrapper)
	{
		char* data = nullptr;
		int32_t size = 0;

		if (!wrapper->GetResponseBody(&data, &size))
			return;

		std::string token = AGBinary::GetString(data, size, "token");
		if (token.empty())
			return;

		HookMetadata::sUserKeys.szAccessToken = token;
		printfSuccess("Access token captured (%zu chars)", token.size());

		if (SettingsMgr->ShouldLog(Log::Verbose))
			printf("Stored Access Token: %s\n", token.c_str());

		CurlCleanupIfDone();
	}

	__int64 __fastcall CurlMultiAddHandleProxy(__int64 multiHandle, __int64 easyHandle)
	{
		if (!Features::IsActive(Features::Id::Curl))
			return MK12::CurlMultiAddHandle(multiHandle, easyHandle);

		if (SettingsMgr->ShouldFlood(SettingsMgr->Floods.bCurl))
			printf("[CURL] multi_add_handle multi=%p easy=%p\n", (void*)multiHandle, (void*)easyHandle);

		if (!curlSawRequest)
		{
			if (CurlHandleStructs.count(easyHandle))
				ParseAccessRequest(CurlHandleStructs[easyHandle]);
		}

		return MK12::CurlMultiAddHandle(multiHandle, easyHandle);
	}

	__int64 __fastcall CurlMultiInfoReadProxy(__int64 multiHandle, __int64* msgsInQueue)
	{
		__int64 result = MK12::CurlMultiInfoRead(multiHandle, msgsInQueue);

		if (result && Features::IsActive(Features::Id::Curl))
		{
			if (SettingsMgr->ShouldFlood(SettingsMgr->Floods.bCurl))
				printf("[CURL] multi_info_read result=%p msgs_in_queue=%lld\n", (void*)result, msgsInQueue ? *msgsInQueue : -1);

			if (*(uint32_t*)result == 1)
			{
				__int64 easyHandle = *(__int64*)(result + 8);

				if (!curlSawResponse)
				{
					if (CurlHandleUrls.count(easyHandle) && CurlHandleUrls[easyHandle].find("/access") != std::string::npos && CurlHandleStructs.count(easyHandle))
						ParseAccessResponse(CurlHandleStructs[easyHandle]);
				}

				CurlHandleUrls.erase(easyHandle);
			}
		}

		return result;
	}
};

// Hooks
namespace MK12Hook::Hooks {

	bool DisablePakSigning()
	{
		printf("\n==DisablePakSigning==\n");

		uint64_t patAddr = GamePatcher->ResolvePattern(SettingsMgr->pPakTocCheck, "PakTocCheck");
		if (!patAddr)
			return false;

		uint64_t getterAddr = ProcessPatch::ResolveDestination(patAddr + 9);
		if (!getterAddr)
		{
			printfError("Couldn't resolve the pak signing keys getter");
			return false;
		}

		if (!GamePatcher->ReplaceFunctionWith(getterAddr, MK12Hook::Proxies::GetUnboundPakSigningKeysDelegate, "PakSigningKeys"))
			return false;

		if (SettingsMgr->ShouldLog(Log::Verbose))
			printf("Pak signing keys getter at: %p\n", (void*)getterAddr);

		printfSuccess("Pak Signing Disabled");

		return true;
	}

	uint64_t FindNameFunction(const std::string& pattern, const char* name, uint64_t callOffset, uint64_t backToStart)
	{
		uint64_t patAddr = GamePatcher->ResolvePattern(pattern, name);
		if (!patAddr)
			return 0;

		if (!MK12::FNameToWStr)
			MK12::FNameToWStr = (MK12::FNameToWStrType*)ProcessPatch::ResolveDestination(patAddr + callOffset);

		uint64_t start = patAddr - backToStart;
		if (*(uint8_t*)start != 0x48)
		{
			printfError("%s start not found!", name);
			return 0;
		}

		return start;
	}

	bool UNameTableGetter()
	{
		printf("\n==UNameObjectGetter==\n");

		uint64_t patAddr = GamePatcher->ResolvePattern(SettingsMgr->pUNameObjGetPat, "UNameObjGet");
		if (!patAddr)
			return false;

		uint64_t* lpPattern = (uint64_t*)patAddr;

		uint64_t UNameMain	= ProcessPatch::ResolveDestination((uint64_t)lpPattern, 2, 7, 4) - 0x8;

		uint64_t UNameSub	= ProcessPatch::ResolveDestination((uint64_t)lpPattern + 0x12, 3, 7, 4);

		if (SettingsMgr->ShouldLog(Log::Verbose))
		{
			printf("UNameMain Object found at: %p\n", (uint64_t*)UNameMain);
			printf("UNameSub Object found at: %p\n", (uint64_t*)UNameSub);
		}

		MK12::UNameTable = (MK12::UNameTableStruct*)UNameSub;
		MK12::UMainNameTable = (MK12::UNameTableMainStruct*)UNameMain;

		printfSuccess("UName Objects Saved!\n");

		printf("\n==InitializeNameTableProxy==\n");

		uint64_t InitNameTableFuncAddr = (uint64_t)lpPattern + 0x22;
		if (*(uint8_t*)InitNameTableFuncAddr != 0xE8)
		{
			printfError("InitializeNameTable Function not found!\n");
			return false;
		}

		if (SettingsMgr->ShouldLog(Log::Verbose))
		{
			printf("InitializeNameTable Function found at: %p\n", (uint64_t*)InitNameTableFuncAddr);
		}

		MK12::InitializeNameTable = (MK12::InitializeNameTableType*)ProcessPatch::ResolveDestination(InitNameTableFuncAddr);
		printfSuccess("InitializeNameTableFunction!\n");

		return true;
	}

	bool NameTableHooks()
	{
		printf("\n==NameTableHooks==\n");
		MK12::ReadFNameToWStrWithIdStart = (uint64_t*)FindNameFunction(SettingsMgr->pFPathLoadPat, "FPathLoad", 0xB, 0x6F);
		MK12::ReadFNameToWStrNoIdStart = (uint64_t*)FindNameFunction(SettingsMgr->pFPath2LoadPat, "FPath2Load", 0xB, 0x55);
		MK12::ReadFNameToWStrCommonStart = (uint64_t*)FindNameFunction(SettingsMgr->pFPathCLoadPat, "FPathCLoad", 0x0, 0x10);
		if (!MK12::ReadFNameToWStrWithIdStart || !MK12::ReadFNameToWStrNoIdStart || !MK12::ReadFNameToWStrCommonStart
		   || !MK12::FNameToWStr || !UNameTableGetter()
		)
		{
			printfError("Name Table not working!");
			return false;
		}

		GamePatcher->ReplaceFunctionWith((uint64_t)MK12::ReadFNameToWStrWithIdStart, MK12::Remake::FNameInfoToWStringWithId, "FPathLoad");
		GamePatcher->ReplaceFunctionWith((uint64_t)MK12::ReadFNameToWStrNoIdStart, MK12::Remake::FNameInfoToWStringNoId, "FPath2Load");
		GamePatcher->ReplaceFunctionWith((uint64_t)MK12::ReadFNameToWStrCommonStart, MK12::Remake::FNameInfoToWString, "FPathCLoad");
		printfSuccess("Name Table On");
		return true;
	}

	bool OverrideGameEndpointsData()
	{
		printf("\n==OverrideGameEndpointsData==\n");

		if (SettingsMgr->szServerUrl.empty())
		{
			printfWarning("Server Url is empty or not specified. Skipping!");
			return false;
		}

		return GamePatcher->ProxyByPattern(SettingsMgr->pEndpointLoader, "EndpointLoader", 0x00,
			MK12Hook::Proxies::OverrideGameEndpoint, &MK12::GetEndpointKeyValue, PATCH_CALL);
	}

	bool PrivateServerHooks()
	{
		if (!OverrideGameEndpointsData())
			return false;

		HookMetadata::eServerProxyMode = HookMetadata::PROXY_CONFIG;
		printfInfo("Private Server: %s", SettingsMgr->szServerUrl.c_str());
		return true;
	}

	bool ProfileGetterHooks()
	{
		printf("\n==ProfileGetterHooks==\n");
		uint64_t patAddr = GamePatcher->ResolvePattern(SettingsMgr->pOnlineSubsystem, "OnlineSubsystem");
		if (patAddr)
			OnlineIds::SetSubsystemGetter((void*)ProcessPatch::ResolveDestination(patAddr));
		else
			printfWarning("Profile Getter: online ids only show once Floyd's challenges are read");

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pOnlineCheck, "OnlineCheck");
		if (patAddr)
			OnlineIds::SetOnlineCheck((void*)ProcessPatch::ResolveDestination(patAddr + 3), (void*)ProcessPatch::ResolveDestination(patAddr + 27));
		else
			printfWarning("Profile Getter: can't tell offline from online, online ids are read for a minute from the main menu");

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pAuthToken, "AuthToken");
		if (patAddr)
			OnlineIds::SetAuthReaders((void*)patAddr, (void*)ProcessPatch::ResolveDestination(patAddr + 21), (void*)ProcessPatch::ResolveDestination(patAddr + 37));
		else
			printfWarning("Profile Getter: the access token and the platform ticket can't be read in this version of the game");

		return GamePatcher->ProxyByPattern(SettingsMgr->pProfileGetter, "ProfileGetter", 30,
			MK12Hook::Proxies::MKWScanfProxyForCrypto, &MK12::MKWScanf, PATCH_CALL);
	}

	bool ResolveVersionFunctions()
	{
		printf("\n==ResolveVersionFunctions==\n");
		uint64_t patAddr;

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pNRSClientVersion, "NRSClientVersion");
		if (patAddr)
			MK12::GetNRSClientVersion = (MK12::GetNRSClientVersionType*)ProcessPatch::ResolveDestination(patAddr + 3);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pBuildVersion, "BuildVersion");
		if (patAddr)
			MK12::GetBuildVersion = (MK12::GetBuildVersionType*)ProcessPatch::ResolveDestination(patAddr + 29);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pBuildDate, "BuildDate");
		if (patAddr)
		{
			uint64_t intermediate = ProcessPatch::ResolveDestination(patAddr + 23);
			if (intermediate)
				MK12::GetBuildDate = (MK12::GetBuildDateType*)ProcessPatch::ResolveDestination(intermediate + 0xD);
		}

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pChangelist, "Changelist");
		if (patAddr)
			MK12::GetChangelist = (MK12::GetChangelistType*)ProcessPatch::ResolveDestination(patAddr + 15);

		int resolved = 0;

		if (MK12::GetBuildDate)
		{
			if (SettingsMgr->ShouldLog(Log::Verbose))
				printf("Build Date: %ws\n", MK12::GetBuildDate());

			resolved++;
		}

		if (MK12::GetBuildVersion)
		{
			if (SettingsMgr->ShouldLog(Log::Verbose))
				printf("Build Version: %ws\n", MK12::GetBuildVersion());

			resolved++;
		}

		if (MK12::GetChangelist)
		{
			if (SettingsMgr->ShouldLog(Log::Verbose))
				printf("Changelist: %d\n", MK12::GetChangelist());

			resolved++;
		}

		if (MK12::GetNRSClientVersion)
			resolved++;

		if (resolved == 4)
			printfSuccess("Resolved %d/4 version functions", resolved);
		else if (resolved > 0)
			printfWarning("Resolved %d/4 version functions", resolved);
		else
			printfError("Resolved %d/4 version functions", resolved);

		return resolved > 0;
	}

	void GameStateTick(void*)
	{
		GameState::Tick();
	}

	void MessageBoxTick(void*)
	{
		GameMessageBox::Tick();
	}

	void ToastTick(void*)
	{
		GameToast::Tick();
	}

	void FloydTowerAlertTick(void*)
	{
		FloydTowerAlert::Tick();
	}

	void ProfileTick(void*)
	{
		OnlineIds::Tick();
	}

	void ModSettingsTick(void*)
	{
		ModSettings::Tick();
	}

	void AttractModeTick(void*)
	{
		AttractMode::Tick();
	}

	void PauseMenuTick(void*)
	{
		PauseMenu::Tick();
	}

	void AddFrameTickHandlers()
	{
		Events::Add(Events::Id::FrameTick, (void*)GameStateTick, nullptr, Events::Priority::GameState);
		Events::Add(Events::Id::FrameTick, (void*)MessageBoxTick, nullptr, Events::Priority::MessageBox);
		Events::Add(Events::Id::FrameTick, (void*)ToastTick, nullptr, Events::Priority::Toast);
		Events::Add(Events::Id::FrameTick, (void*)FloydTowerAlertTick, nullptr, Events::Priority::FloydTowerAlert);
		Events::Add(Events::Id::FrameTick, (void*)ProfileTick, nullptr, Events::Priority::Profile);
		Events::Add(Events::Id::FrameTick, (void*)ModSettingsTick, nullptr, Events::Priority::ModSettings);
		Events::Add(Events::Id::FrameTick, (void*)AttractModeTick, nullptr, Events::Priority::AttractMode);
		Events::Add(Events::Id::FrameTick, (void*)PauseMenuTick, nullptr, Events::Priority::PauseMenu);
	}

	bool GameStateHooks()
	{
		printf("\n==GameStateHooks==\n");
		uint64_t patAddr;

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pOnlineModeCheck, "OnlineModeCheck");
		if (patAddr)
		{
			MK12::GetModeManager = (MK12::GetModeManagerType*)ProcessPatch::ResolveDestination(patAddr + 8);
			MK12::GameModeOnlineClass = (MK12::GameModeOnlineClassType*)ProcessPatch::ResolveDestination(patAddr + 16);
			MK12::IsModeOnStack = (MK12::IsModeOnStackType*)ProcessPatch::ResolveDestination(patAddr + 27);
		}

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pMainLoop, "MainLoop");
		if (patAddr)
			MK12::lpEngineExitRequested = (uint8_t*)ProcessPatch::ResolveDestination(patAddr + 12, 2, 7, 4);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pModeManagerGetter, "ModeManagerGetter");
		if (patAddr)
			MK12::lpGamePhaseOwner = (uint64_t*)ProcessPatch::ResolveDestination(patAddr + 7, 3, 7, 4);

		if (!GameState::IsReady())
		{
			printfError("Game State not working!");
			return false;
		}

		AddFrameTickHandlers();

		if (!GamePatcher->ProxyByPattern(SettingsMgr->pFrameTick, "FrameTick", 6,
				MK12Hook::Proxies::FrameTickProxy, &MK12::FrameTick, PATCH_CALL)
		)
		{
			printfError("Game State not working!");
			return false;
		}

		printfSuccess("Game State On");
		return true;
	}

	int MessageBoxInputUpdate(void* input, void*)
	{
		if (!GameMessageBox::IsTakingInput())
			return 0;

		GameMessageBox::OnInputUpdate((MK12::FPlayerInput*)input);
		return 1;
	}

	int MessageBoxInputPressed(void* player, int32_t input, void* id, uint32_t flags, void*)
	{
		if (!GameMessageBox::IsTakingInput())
			return SDK_PASS;

		if (!GameMessageBox::IsOwnButton((MK12::FString*)id))
			return 0;

		MK12::PlayerInputPressed(player, input, (MK12::FString*)id, flags);
		return GameMessageBox::TakePress(input);
	}

	int ModSettingsInputUpdate(void* input, void*)
	{
		ModSettings::OnInputUpdate((MK12::FPlayerInput*)input);
		return 0;
	}

	void AddInputHandlers()
	{
		Events::Add(Events::Id::InputUpdate, (void*)MessageBoxInputUpdate, nullptr, Events::Priority::MessageBox);
		Events::Add(Events::Id::InputPressed, (void*)MessageBoxInputPressed, nullptr, Events::Priority::MessageBox);
		Events::Add(Events::Id::InputUpdate, (void*)ModSettingsInputUpdate, nullptr, Events::Priority::ModSettings);
	}

	bool GameMessageBoxHooks()
	{
		printf("\n==GameMessageBoxHooks==\n");
		uint64_t patAddr;

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pTextFromString, "TextFromString");
		if (patAddr)
			MK12::TextFromString = (MK12::TextFromStringType*)ProcessPatch::ResolveDestination(patAddr + 4);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pMessageBoxSetTitle, "MessageBoxSetTitle");
		if (patAddr)
			MK12::MessageBoxSetTitle = (MK12::MessageBoxSetTitleType*)ProcessPatch::ResolveDestination(patAddr + 15);

		MK12::FindText = (MK12::FindTextType*)GamePatcher->ResolvePattern(SettingsMgr->pFindText, "FindText");
		MK12::MessageBoxConstruct = (MK12::MessageBoxConstructType*)GamePatcher->ResolvePattern(SettingsMgr->pMessageBoxConstruct, "MessageBoxConstruct");
		MK12::MessageBoxAddButton = (MK12::MessageBoxAddButtonType*)GamePatcher->ResolvePattern(SettingsMgr->pMessageBoxAddButton, "MessageBoxAddButton");
		MK12::MessageBoxShow = (MK12::MessageBoxShowType*)GamePatcher->ResolvePattern(SettingsMgr->pMessageBoxShow, "MessageBoxShow");
		MK12::MessageBoxClose = (MK12::MessageBoxCloseType*)GamePatcher->ResolvePattern(SettingsMgr->pMessageBoxClose, "MessageBoxClose");
		MK12::MessageBoxDestruct = (MK12::MessageBoxDestructType*)GamePatcher->ResolvePattern(SettingsMgr->pMessageBoxDestruct, "MessageBoxDestruct");

		if (!GameMessageBox::IsReady())
		{
			printfError("Game Message Box not working!");
			return false;
		}

		MK12::GetLocalPlayerInfo = (MK12::GetLocalPlayerInfoType*)GamePatcher->ResolvePattern(SettingsMgr->pLocalPlayerInfo, "LocalPlayerInfo");
		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pMessageBoxCallback, "MessageBoxCallback");
		if (patAddr)
		{
			MK12::MessageBoxCallback.Function = (void*)ProcessPatch::ResolveDestination(patAddr, 3, 7, 4);
			MK12::MessageBoxCallback.VTable = (void*)ProcessPatch::ResolveDestination(patAddr + 11, 3, 7, 4);
			MK12::MessageBoxCallback.Invoker = (void*)ProcessPatch::ResolveDestination(patAddr + 22, 3, 7, 4);
		}

		if (!MK12::GetLocalPlayerInfo || !MK12::MessageBoxCallback.IsReady())
			printfWarning("Game Message Box: Keyboard, controller and sounds may not work on its buttons");

		AddInputHandlers();

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pPlayerInputPressed, "PlayerInputPressed");
		uint64_t inputStart = 0;
		if (patAddr)
			inputStart = ProcessPatch::ResolveDestination(patAddr + 3);

		if (!inputStart || !GamePatcher->ProxyFunctionAt(inputStart, MK12Hook::Proxies::PlayerInputPressedProxy, &MK12::PlayerInputPressed, "PlayerInputPressed"))
			printfWarning("Game Message Box: The screen behind a message box may take its button presses");

		uint64_t updateStart = GamePatcher->ResolvePattern(SettingsMgr->pPlayerInputUpdate, "PlayerInputUpdate");
		if (!updateStart || !GamePatcher->ProxyFunctionAt(updateStart, MK12Hook::Proxies::PlayerInputUpdateProxy, &MK12::PlayerInputUpdate, "PlayerInputUpdate"))
			printfWarning("Game Message Box: Keyboard and controller may not reach its buttons");

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pToastDriverCall, "ToastDriverCall");
		if (patAddr)
			MK12::ToastDriver = (MK12::ToastDriverType*)ProcessPatch::ResolveDestination(patAddr);

		MK12::ToastEnqueue = (MK12::ToastEnqueueType*)GamePatcher->ResolvePattern(SettingsMgr->pToastEnqueue, "ToastEnqueue");
		MK12::Realloc = (MK12::ReallocType*)GamePatcher->ResolvePattern(SettingsMgr->pRealloc, "Realloc");

		if (!GameToast::IsReady())
			printfWarning("Game Toast not found, notifications won't show");

		if (!MK12::MessageBoxSetTitle)
			printfWarning("Game Message Box titles not found, popups show without them");

		printfSuccess("Game Message Box On");
		return true;
	}

	int ModSettingsFindText(void* out, const wchar_t* table, const wchar_t* key, void*)
	{
		return ModSettings::FindText((MK12::FText*)out, table, key);
	}

	bool ModSettingsHooks()
	{
		printf("\n==ModSettingsHooks==\n");
		uint64_t patAddr;

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pMenuEntryConstruct, "MenuEntryConstruct");
		if (patAddr)
			MK12::MenuEntryConstruct = (MK12::MenuEntryConstructType*)ProcessPatch::ResolveDestination(patAddr);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pSettingsTabConstruct, "SettingsTabConstruct");
		if (patAddr)
			MK12::SettingsTabConstruct = (MK12::SettingsTabConstructType*)ProcessPatch::ResolveDestination(patAddr + 7);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pSettingsTabDestruct, "SettingsTabDestruct");
		if (patAddr)
			MK12::SettingsTabDestruct = (MK12::SettingsTabDestructType*)ProcessPatch::ResolveDestination(patAddr + 4);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pGrowArray, "GrowArray");
		if (patAddr)
			MK12::GrowArray = (MK12::GrowArrayType*)ProcessPatch::ResolveDestination(patAddr + 3);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pStringReserve, "StringReserve");
		if (patAddr)
			MK12::StringReserve = (MK12::StringReserveType*)ProcessPatch::ResolveDestination(patAddr + 12);

		uint64_t findTextPlatformStart = GamePatcher->ResolvePattern(SettingsMgr->pFindTextPlatform, "FindTextPlatform");

		uint64_t findTextStart = (uint64_t)MK12::FindText;

		if (!MK12::MenuEntryConstruct || !MK12::SettingsTabConstruct || !MK12::SettingsTabDestruct || !MK12::GrowArray
		   || !MK12::StringReserve || !findTextPlatformStart || !findTextStart
		)
		{
			printfError("Mod Settings not working!");
			return false;
		}

		Events::Add(Events::Id::FindText, (void*)ModSettingsFindText, nullptr, Events::Priority::ModSettings);

		if (!GamePatcher->ProxyByPattern(SettingsMgr->pSettingsCopyTabs, "SettingsCopyTabs", 8,
				MK12Hook::Proxies::SettingsCopyTabsProxy, &MK12::SettingsCopyTabs, PATCH_CALL)
		   || !GamePatcher->ProxyByPattern(SettingsMgr->pSettingsBuildTabs, "SettingsBuildTabs", 0,
				MK12Hook::Proxies::SettingsBuildTabsProxy, &MK12::SettingsBuildTabs, PATCH_CALL)
		   || !GamePatcher->ProxyFunctionAt(findTextStart, MK12Hook::Proxies::FindTextProxy, &MK12::FindText, "FindText")
		   || !GamePatcher->ProxyFunctionAt(findTextPlatformStart, MK12Hook::Proxies::FindTextPlatformProxy, &MK12::FindTextPlatform, "FindTextPlatform")
		)
		{
			printfError("Mod Settings not working!");
			return false;
		}

		ModMenu::AddEntry();

		MK12::MemoryFree = (MK12::MemoryFreeType*)GamePatcher->ResolvePattern(SettingsMgr->pMemoryFree, "MemoryFree");
		if (!MK12::MemoryFree || !GamePatcher->ProxyByPattern(SettingsMgr->pMainMenuCopyTabs, "MainMenuCopyTabs", 9, MK12Hook::Proxies::MainMenuCopyTabsProxy, &MK12::MainMenuCopyTabs, PATCH_CALL))
			printfWarning("Mod Settings: No %ls entry in the main menu, the tab in Settings still works", HookInfo.szMainMenuEntry);

		if (!GamePatcher->ProxyByPattern(SettingsMgr->pSettingsVersionText, "SettingsVersionText", 9,
				MK12Hook::Proxies::SettingsVersionTextProxy, &MK12::SettingsVersionText, PATCH_CALL)
		)
			printfWarning("Mod Settings: Our menu shows the game's version");

		uint64_t runStart = GamePatcher->ResolvePattern(SettingsMgr->pSettingsRun, "SettingsRun");
		if (!runStart || !GamePatcher->ProxyFunctionAt(runStart, MK12Hook::Proxies::SettingsRunProxy, &MK12::SettingsRun, "SettingsRun"))
			printfWarning("Mod Settings: The restart question shows while you're still in the menu");

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pSettingsPageSwitch, "SettingsPageSwitch");
		if (patAddr && *(uint8_t*)(patAddr + 5) == 0xE8 && *(uint8_t*)(patAddr + 19) == 0xE8 && *(uint8_t*)(patAddr + 64) == 0xE8)
		{
			MK12::SettingsUnfocusRow = (MK12::SettingsScreenStepType*)ProcessPatch::ResolveDestination(patAddr + 5);
			MK12::SettingsShowPage = (MK12::SettingsScreenStepType*)ProcessPatch::ResolveDestination(patAddr + 19);
			MK12::SettingsRefreshFooter = (MK12::SettingsScreenStepType*)ProcessPatch::ResolveDestination(patAddr + 64);

			if (*(uint8_t*)(patAddr + 56) == 0xE8)
				MK12::SettingsFocusRows = (MK12::SettingsFocusRowsType*)ProcessPatch::ResolveDestination(patAddr + 56);
		}

		if (!MK12::SettingsUnfocusRow)
			printfWarning("Mod Settings: No SECTION rows, each page gets its own entry");

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pPromptText, "PromptText");
		if (patAddr && *(uint8_t*)(patAddr + 12) == 0xE8)
			MK12::PromptText = (MK12::PromptTextType*)ProcessPatch::ResolveDestination(patAddr + 12);

		if (!MK12::PromptText || !MK12::Realloc || !GamePatcher->ProxyByPattern(SettingsMgr->pFooterBuild, "FooterBuild", 0, MK12Hook::Proxies::FooterBuildProxy, &MK12::FooterBuild, PATCH_CALL))
			printfWarning("Mod Settings: No COPY button, values can be read in the description");

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pGrowPauseEntries, "GrowPauseEntries");
		if (patAddr)
			MK12::GrowPauseEntries = (MK12::GrowPauseEntriesType*)ProcessPatch::ResolveDestination(patAddr + 32);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pPanelHolder, "PanelHolder");
		if (patAddr && *(uint8_t*)(patAddr + 25) == 0xE8 && *(uint8_t*)(patAddr + 41) == 0xE8)
		{
			MK12::GameAlloc = (MK12::GameAllocType*)ProcessPatch::ResolveDestination(patAddr + 25);
			MK12::PanelHolderConstruct = (MK12::PanelHolderConstructType*)ProcessPatch::ResolveDestination(patAddr + 41);
		}

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pPauseSelectedIndex, "PauseSelectedIndex");
		if (patAddr)
			MK12::PauseSelectedIndex = (MK12::PauseSelectedIndexType*)ProcessPatch::ResolveDestination(patAddr + 12);

		if (!MK12::StaticFindObject)
			MK12::StaticFindObject = (MK12::StaticFindObjectType*)GamePatcher->ResolvePattern(SettingsMgr->pStaticFindObject, "StaticFindObject");

		if (!MK12::StaticLoadObject)
			MK12::StaticLoadObject = (MK12::StaticLoadObjectType*)GamePatcher->ResolvePattern(SettingsMgr->pStaticLoadObject, "StaticLoadObject");

		if (!MK12::StaticConstructObject)
			MK12::StaticConstructObject = (MK12::StaticConstructObjectType*)GamePatcher->ResolvePattern(SettingsMgr->pStaticConstructObject, "StaticConstructObject");

		if (!MK12::ObjectArray && (patAddr = GamePatcher->ResolvePattern(SettingsMgr->pObjectArray, "ObjectArray")))
			MK12::ObjectArray = (void*)ProcessPatch::ResolveDestination(patAddr + 13, 3, 7, 4);

		patAddr = GamePatcher->ResolvePattern(SettingsMgr->pTransientPackageCall, "TransientPackageCall");
		if (patAddr && *(uint8_t*)patAddr == 0xE8)
			MK12::TransientPackage = (MK12::TransientPackageType*)ProcessPatch::ResolveDestination(patAddr);

		uint64_t closeStart = GamePatcher->ResolvePattern(SettingsMgr->pPauseClose, "PauseClose");
		bool isPause = MK12::GrowPauseEntries && MK12::GameAlloc && MK12::PanelHolderConstruct && MK12::StaticFindObject
		              && MK12::StaticLoadObject && MK12::StaticConstructObject && MK12::ObjectArray && MK12::TransientPackage
		              && closeStart && GamePatcher->ProxyFunctionAt(closeStart, MK12Hook::Proxies::PauseCloseProxy, &MK12::PauseClose, "PauseClose")
		              && GamePatcher->ProxyByPattern(SettingsMgr->pPausePanelPageSetup, "PausePanelPageSetup", 13,
				MK12Hook::Proxies::PausePanelPageSetupProxy, &MK12::PausePanelPageSetup, PATCH_CALL)
		              && GamePatcher->ProxyByPattern(SettingsMgr->pPauseCollectEntries, "PauseCollectEntries", 8,
				MK12Hook::Proxies::PauseCollectEntriesProxy, &MK12::PauseCollectEntries, PATCH_CALL);
		if (!isPause)
			printfWarning("Mod Settings: No MOD SETTINGS in the pause menu");

		printfSuccess("Mod Settings On");
		return true;
	}

	int PakModsMountSkip(const wchar_t* pakPath, void*)
	{
		return PakMods::IsDisabled(pakPath);
	}

	bool PakModsHooks()
	{
		printf("\n==PakModsHooks==\n");
		PakMods::Init();
		Events::Add(Events::Id::MountSkip, (void*)PakModsMountSkip, nullptr, Events::Priority::Default);

		uint64_t mountStart = GamePatcher->ResolvePattern(SettingsMgr->pPakMount, "PakMount");
		if (!mountStart || !GamePatcher->ProxyFunctionAt(mountStart, MK12Hook::Proxies::PakMountProxy, &MK12::PakMount, "PakMount"))
		{
			printfError("Pak Mods not working!");
			return false;
		}

		printfSuccess("Pak Mods On");
		return true;
	}

	bool AttractModeHooks()
	{
		printf("\n==AttractModeHooks==\n");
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

	bool FloydTowerAlertHooks()
	{
		printf("\n==FloydTowerAlertHooks==\n");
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
		static int installed = -1;
		if (installed >= 0)
			return installed == 1;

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

		installed = isDirect && virtuals > 0;
		return installed == 1;
	}

	void FightStarting()
	{
		Events::Notify(Events::Id::FightStart);
	}

	void AnnouncerFightStart(void*)
	{
		if (Features::IsInstalled(Features::Id::Announcer))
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

	void EngineConfigInject(void*)
	{
		EngineConfig::Inject();
	}

	bool EngineConfigHooks()
	{
		printf("\n==EngineConfigHooks==\n");
		EngineConfig::Scan();
		uint64_t globals = GamePatcher->ResolvePattern(SettingsMgr->pConfigGlobals, "ConfigGlobals");

		EngineConfig::GameFunctions functions = {};

		if (globals)
		{
			functions.lpConfig = (void**)ProcessPatch::ResolveDestination(globals, 3, 7, 4);
			functions.lpEngineIniName = (void*)ProcessPatch::ResolveDestination(globals + 0x24, 3, 7, 4);
		}

		functions.lpSetString = (void*)GamePatcher->ResolvePattern(SettingsMgr->pConfigSetString, "ConfigSetString");
		functions.lpGetString = (void*)GamePatcher->ResolvePattern(SettingsMgr->pConfigGetString, "ConfigGetString");
		functions.lpFindFile = (void*)GamePatcher->ResolvePattern(SettingsMgr->pConfigFindFile, "ConfigFindFile");
		MK12::LoadFileToString = (MK12::LoadFileToStringType*)GamePatcher->ResolvePattern(SettingsMgr->pLoadFileToString, "LoadFileToString");
		if (!functions.lpConfig || !functions.lpEngineIniName || !functions.lpSetString || !functions.lpGetString
		   || !GamePatcher->ProxyByPattern(SettingsMgr->pConfigInit, "ConfigInit", 9,
				MK12Hook::Proxies::ConfigInitProxy, &MK12::InitializeConfigSystem, PATCH_CALL)
		)
		{
			printfError("Engine Config not working!");
			return false;
		}

		EngineConfig::SetGameFunctions(functions);
		Events::Add(Events::Id::ConfigLoaded, (void*)EngineConfigInject, nullptr, Events::Priority::Default);

		if (!MK12::LoadFileToString)
			printfWarning("Engine Config: only loose Engine.ini files, none from inside paks");

		printfSuccess("Engine Config On");
		return true;
	}

	void* StringSwapName(void* name, void*)
	{
		if (!Features::IsActive(Features::Id::StringSwap))
			return nullptr;

		return HookMetadata::FSwapTable.get(((MK12::FName*)name)->ToStr());
	}

	bool StringSwapHooks()
	{
		MK12Hook::Mods::StringSwaps();
		Events::Add(Events::Id::NameSwap, (void*)StringSwapName, nullptr, Events::Priority::Default);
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

	bool PatchCurl()
	{
		printf("\n==PatchCurl==\n");
		int capabilities = 0;

		// URL Redirect capability
		if (!SettingsMgr->pCurlSetOpt.empty())
		{
			uint64_t patAddr = GamePatcher->ResolvePattern(SettingsMgr->pCurlSetOpt, "CurlSetOpt");
			if (patAddr && GamePatcher->ProxyFunctionAt(patAddr - 0x12, MK12Hook::Proxies::CurlSetOptProxy, &MK12::CurlSetOpt, "curl_easy_setopt"))
			{
				HookMetadata::ActiveModsMap["bCurlRedirect"] = true;
				printfSuccess("Curl: URL Redirect Enabled");
				capabilities++;
			}
		}

		// Request Capture capability
		if (!SettingsMgr->pCurlMultiAddHandle.empty())
		{
			uint64_t patAddr = GamePatcher->ResolvePattern(SettingsMgr->pCurlMultiAddHandle, "CurlMultiAddHandle");
			if (patAddr && GamePatcher->ProxyFunctionAt(patAddr - 0xD, MK12Hook::Proxies::CurlMultiAddHandleProxy, &MK12::CurlMultiAddHandle, "curl_multi_add_handle"))
			{
				HookMetadata::ActiveModsMap["bCurlRequestCapture"] = true;
				printfSuccess("Curl: Request Capture Enabled");
				capabilities++;
			}
		}

		// Response Capture capability
		if (!SettingsMgr->pCurlMultiInfoRead.empty())
		{
			uint64_t patAddr = GamePatcher->ResolvePattern(SettingsMgr->pCurlMultiInfoRead, "CurlMultiInfoRead");
			if (patAddr && GamePatcher->ProxyFunctionAt(patAddr - 0x13, MK12Hook::Proxies::CurlMultiInfoReadProxy, &MK12::CurlMultiInfoRead, "curl_multi_info_read"))
			{
				HookMetadata::ActiveModsMap["bCurlResponseCapture"] = true;
				printfSuccess("Curl: Response Capture Enabled");
				capabilities++;
			}
		}

		if (capabilities > 0)
			printfSuccess("Curl Interception Active (%d/3)", capabilities);
		else
			printfError("Curl Interception: No capabilities enabled");

		return capabilities > 0;
	}

};

namespace MK12Hook::Mods {
	int StringSwaps()
	{
		printf("\n==Swapping Strings==\n");
		std::ifstream file(HookInfo.szStringSwapFile);

		CPPython::string line;
		int iSwapsAmount = 0;

		if (!file.is_open())
		{
			printfInfo("No %s, nothing to swap", HookInfo.szStringSwapFile);
			return 0;
		}

		while (std::getline(file, line))
		{
			CPPython::string stripped_line = line.strip();
			auto parts = stripped_line.split("->");

			if (parts.size() == 2)
			{
				CPPython::string a1 = parts[0].strip(" ");

				CPPython::string a2 = parts[1].strip(" ");
				HookMetadata::FSwapTable.insert(a1.c_str(), a2.c_str());
				std::cout << "Inserted: " << a1 << " -> " << a2 << std::endl;
				iSwapsAmount++;
			}
		}

		file.close();
		printfYellow("%d Strings swapped.\n", iSwapsAmount);
		return iSwapsAmount;
	}
}

namespace HookMetadata {
	HHOOK KeyboardProcHook = nullptr;
	HMODULE CurrentDllModule = NULL;
	HANDLE Console = NULL;
};