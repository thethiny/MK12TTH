#include "../game/mkutils.h"

#include "../core/Events.h"
#include "../game/mk12.h"
#include "../patch/GamePatchManager.h"
#include "Input.h"

namespace Input {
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

	void Hook()
	{
		uint64_t patAddr = GamePatcher->ResolvePattern(PatternsMgr->pPlayerInputPressed, "PlayerInputPressed");
		uint64_t inputStart = 0;
		if (patAddr)
			inputStart = ProcessPatch::ResolveDestination(patAddr + 3);

		if (!inputStart || !GamePatcher->ProxyFunctionAt(inputStart, PlayerInputPressedProxy, &MK12::PlayerInputPressed, "PlayerInputPressed"))
			printfWarning("Couldn't hook button presses, the screen behind a message box may take them");

		uint64_t updateStart = GamePatcher->ResolvePattern(PatternsMgr->pPlayerInputUpdate, "PlayerInputUpdate");
		if (!updateStart || !GamePatcher->ProxyFunctionAt(updateStart, PlayerInputUpdateProxy, &MK12::PlayerInputUpdate, "PlayerInputUpdate"))
			printfWarning("Couldn't hook input updates, message box buttons may not respond to keyboard or controller");
	}
}
