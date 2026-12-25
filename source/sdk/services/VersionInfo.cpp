#include "sdk/game/mkutils.h"
#include "VersionInfo.h"

#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"
#include "sdk/services/GameBuild.h"

namespace VersionInfo {
	// GameBuild first, game function as fallback
	int Changelist()
	{
		if (int changelist = GameBuild::Changelist())
			return changelist;

		if (MK12::GetChangelist)
			return MK12::GetChangelist();

		return 0;
	}

	bool Hook()
	{
		printf("\n==ResolveVersionFunctions==\n");
		uint64_t patAddr;

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pNRSClientVersion, "NRSClientVersion");
		if (patAddr)
			MK12::GetNRSClientVersion = (MK12::GetNRSClientVersionType*)ProcessPatch::ResolveDestination(patAddr + 3);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pBuildVersion, "BuildVersion");
		if (patAddr)
			MK12::GetBuildVersion = (MK12::GetBuildVersionType*)ProcessPatch::ResolveDestination(patAddr + 29);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pBuildDate, "BuildDate");
		if (patAddr)
		{
			uint64_t intermediate = ProcessPatch::ResolveDestination(patAddr + 23);
			if (intermediate)
				MK12::GetBuildDate = (MK12::GetBuildDateType*)ProcessPatch::ResolveDestination(intermediate + 0xD);
		}

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pChangelist, "Changelist");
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
				printf("Changelist: %d\n", Changelist());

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
}
