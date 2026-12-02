#include "../game/mkutils.h"

#include "../core/Features.h"
#include "../game/mk12.h"
#include "../patch/GamePatchManager.h"
#include "KeepRunning.h"

namespace KeepRunning {
	static int32_t* keepRunningFlag = nullptr;
	static bool keepRunningForced = false;
	static int32_t keepRunningGameValue = 0;
	static uint8_t* focusLostFlag = nullptr;

	void Set(bool isOn)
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

	void __fastcall FocusLostStepProxy()
	{
		MK12::FocusLostStep();

		if (Features::IsActive(Features::Id::KeepRunning))
			Set(true);
	}

	void __fastcall FocusLostPauseProxy(void* mode)
	{
		if (!Features::IsActive(Features::Id::KeepRunning))
		{
			MK12::FocusLostPause(mode);
			return;
		}

		uint8_t notPaused = 0;
		if (focusLostFlag)
			GamePatcher->WriteTransient(focusLostFlag, &notPaused, sizeof(notPaused), "FocusLostPaused");
	}

	bool Hook()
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
			isStep = GamePatcher->ProxyCallAt(patAddr + 13, FocusLostStepProxy, &MK12::FocusLostStep, PATCH_CALL, "FocusLost");
			if (isStep)
				printfSuccess("FocusLost Hooked");
		}

		bool isPause = focusLostFlag && GamePatcher->ProxyByPattern(SettingsMgr->pFocusLostPause, "FocusLostPause", 8, FocusLostPauseProxy, &MK12::FocusLostPause, PATCH_JUMP);
		if (!isStep || !isPause)
			printfWarning("[Keep Running]::some screens may still pause without focus");

		printfSuccess("Keep Running On");
		return true;
	}
}
