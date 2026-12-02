#include "sdk/game/mkutils.h"
#include "PakSigning.h"

#include "sdk/patch/GamePatchManager.h"

namespace PakSigning {
	uint64_t* __fastcall GetUnboundPakSigningKeysDelegate()
	{
		static uint64_t unboundDelegate[4] = {};
		return unboundDelegate;
	}

	bool Hook()
	{
		printf("\n==DisablePakSigning==\n");

		uint64_t patAddr = GamePatcher->ResolvePattern(PatternsMgr->pPakTocCheck, "PakTocCheck");
		if (!patAddr)
			return false;

		uint64_t getterAddr = ProcessPatch::ResolveDestination(patAddr + 9);
		if (!getterAddr)
		{
			printfError("Couldn't resolve the pak signing keys getter");
			return false;
		}

		if (!GamePatcher->ReplaceFunctionWith(getterAddr, GetUnboundPakSigningKeysDelegate, "PakSigningKeys"))
			return false;

		if (SettingsMgr->ShouldLog(Log::Verbose))
			printf("Pak signing keys getter at: %p\n", (void*)getterAddr);

		printfSuccess("Pak Signing Disabled");

		return true;
	}
}
