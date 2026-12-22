#include "sdk/game/mkutils.h"
#include "GameState.h"

#include "sdk/core/Events.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"
#include <Windows.h>

namespace GameState {
	constexpr uint8_t	PHASE_LOADING		= 4;
	constexpr ULONGLONG	LOADING_GRACE_MS	= 1500;

	static ULONGLONG lastLoadingTick = 0;
	static bool stateTicked = false;
	static const char* lastBlocker = "starting";
	static bool mainMenuUp = false;
	static uint32_t mainMenuCount = 0;

	bool IsReady()
	{
		return MK12::GetModeManager && MK12::IsModeOnStack && MK12::GameModeOnlineClass && MK12::lpGamePhaseOwner;
	}

	void* ModeManager()
	{
		if (!IsReady())
			return nullptr;

		return MK12::GetModeManager(nullptr);
	}

	bool HasModeManager()
	{
		return ModeManager() != nullptr;
	}

	bool IsOnline()
	{
		void* manager = ModeManager();
		return manager && MK12::IsModeOnStack(manager, MK12::GameModeOnlineClass());
	}

	int GamePhase()
	{
		if (!IsReady())
			return -1;

		uint8_t* owner = *(uint8_t**)MK12::lpGamePhaseOwner;
		if (!owner || !MK12::GamePhaseOffset)
			return -1;

		return owner[MK12::GamePhaseOffset];
	}

	bool IsLoadingPhase()
	{
		return GamePhase() == PHASE_LOADING;
	}

	bool IsLoading()
	{
		return IsLoadingPhase() || (lastLoadingTick && GetTickCount64() - lastLoadingTick < LOADING_GRACE_MS);
	}

	const char* Blocker()
	{
		if (!IsReady())
			return "not ready";

		if (!HasModeManager())
			return "no game world yet";

		if (IsLoading())
			return "loading";

		if (IsOnline())
			return "online";

		return nullptr;
	}

	bool CanShowUI()
	{
		return Blocker() == nullptr;
	}

	bool IsMainMenuUp()
	{
		return mainMenuUp;
	}

	uint32_t MainMenuEntries()
	{
		return mainMenuCount;
	}

	void Tick()
	{
		if (!stateTicked)
		{
			stateTicked = true;

			if (SettingsMgr->ShouldLog(Log::Verbose))
				printf("Game State: Ticking\n");
		}

		if (IsLoadingPhase())
			lastLoadingTick = GetTickCount64();

		bool isUp = CanShowUI() && MK12::ToastDriver && MK12::ToastDriver();
		if (isUp && !mainMenuUp)
		{
			mainMenuCount++;

			if (SettingsMgr->ShouldLog(Log::Verbose))
				printf("Game State: Main menu up\n");
		}

		mainMenuUp = isUp;

		if (SettingsMgr->ShouldLog(Log::Verbose))
		{
			const char* now = Blocker();
			if (now != lastBlocker)
			{
				printf("Game State: %s (phase %d)\n", now ? now : "UI can show", GamePhase());
				lastBlocker = now;
			}
		}
	}

	__int64 __fastcall FrameTickProxy()
	{
		__int64 result = MK12::FrameTick();
		Events::Notify(Events::Id::FrameTick);
		return result;
	}

	void GameStateTick(void*)
	{
		Tick();
	}

	bool Hook()
	{
		printf("\n==GameStateHooks==\n");
		uint64_t patAddr;

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pOnlineModeCheck, "OnlineModeCheck");
		if (patAddr)
		{
			MK12::GetModeManager = (MK12::GetModeManagerType*)ProcessPatch::ResolveDestination(patAddr + 8);
			MK12::GameModeOnlineClass = (MK12::GameModeOnlineClassType*)ProcessPatch::ResolveDestination(patAddr + 16);
			MK12::IsModeOnStack = (MK12::IsModeOnStackType*)ProcessPatch::ResolveDestination(patAddr + 27);
		}

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pMainLoop, "MainLoop");
		if (patAddr)
			MK12::lpEngineExitRequested = (uint8_t*)ProcessPatch::ResolveDestination(patAddr + 12, 2, 7, 4);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pModeManagerGetter, "ModeManagerGetter");
		if (patAddr)
			MK12::lpGamePhaseOwner = (uint64_t*)ProcessPatch::ResolveDestination(patAddr + 7, 3, 7, 4);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pGamePhaseSetter, "GamePhaseSetter");
		if (patAddr)
			MK12::GamePhaseOffset = (uint32_t)ProcessPatch::GetMemberOffset(patAddr + 3); // mov [rcx+0A98h], dl // 0xA98

		if (!MK12::GamePhaseOffset)
			printfWarning("[Game State]::loading screens not detected");

		if (!IsReady())
		{
			printfError("Game State not working!");
			return false;
		}

		Events::AddHandler(Events::Id::FrameTick, (void*)GameStateTick, nullptr, Events::Priority::GameState);

		if (!GamePatcher->ProxyByPattern(PatternsMgr->pFrameTick, "FrameTick", 6,
				FrameTickProxy, &MK12::FrameTick, PATCH_CALL)
		)
		{
			printfError("Game State not working!");
			return false;
		}

		printfSuccess("Game State On");
		return true;
	}
}
