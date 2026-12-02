#include "sdk/game/mkutils.h"
#include "FastBoot.h"

#include "sdk/core/Features.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"

namespace FastBoot {
	constexpr int FAST_BOOT_FULL = 2;

	bool __fastcall BootScreenWaitProxy(int32_t firstBootFrames, int32_t frames, int32_t counter)
	{
		static int32_t lastFrames = -1;
		if (frames != lastFrames)
		{
			lastFrames = frames;

			if (SettingsMgr->ShouldLog(Log::Debug))
				printf("[Fast Boot]::A boot screen goes on instantly instead of waiting %d frames\n", firstBootFrames > frames ? firstBootFrames : frames);
		}

		return true;
	}

	bool __fastcall StudioLogosProxy(const wchar_t* name, int32_t A, int32_t B, int32_t C, int32_t D, void* out)
	{
		if (SettingsMgr->ShouldLog(Log::Debug))
			printf("[Fast Boot]::Skipped the studio logos\n");

		return false;
	}

	bool __fastcall SkipBootMovieProxy(const wchar_t* commandLine, const wchar_t* param)
	{
		if (SettingsMgr->ShouldLog(Log::Debug))
			printf("[Fast Boot]::Skipped the intro movie\n");

		return true;
	}

	bool Hook()
	{
		printf("\n==FastBootHooks==\n");
		int hooked = 0;
		hooked += GamePatcher->ProxyByPattern(PatternsMgr->pBootWaitFirst, "BootWaitFirst", 3,
			BootScreenWaitProxy, &MK12::BootScreenWait, PATCH_CALL);
		hooked += GamePatcher->ProxyByPattern(PatternsMgr->pBootWaitSecond, "BootWaitSecond", 5,
			BootScreenWaitProxy, &MK12::BootScreenWait, PATCH_CALL);
		hooked += GamePatcher->ProxyByPattern(PatternsMgr->pBootWaitThird, "BootWaitThird", 5,
			BootScreenWaitProxy, &MK12::BootScreenWait, PATCH_CALL);
		int wanted = 3;

		if (Features::StartupMode(Features::Id::FastBoot) == FAST_BOOT_FULL)
		{
			wanted += 2;
			hooked += GamePatcher->ProxyByPattern(PatternsMgr->pBootStudioLogos, "BootStudioLogos", 38,
				StudioLogosProxy, &MK12::PlayMovie, PATCH_CALL);
			hooked += GamePatcher->ProxyByPattern(PatternsMgr->pBootMovieSkip, "BootMovieSkip", 44,
				SkipBootMovieProxy, &MK12::CommandLineParam, PATCH_CALL);
		}

		if (hooked)
			printfSuccess("Fast Boot On (%d/%d)", hooked, wanted);
		else
			printfError("Fast Boot not working!");

		return hooked > 0;
	}
}
