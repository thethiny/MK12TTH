#include "sdk/game/mkutils.h"
#include "Input.h"

#include "sdk/core/Events.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"

namespace Input {
	static MK12::PlayerInputPressedType*	originalPressed	= nullptr;
	static MK12::PlayerInputUpdateType*	originalUpdate	= nullptr;

	bool GamePressed(void* player, int32_t input, MK12UE::FString* id, uint32_t flags)
	{
		if (!originalPressed)
			return MK12::PlayerInputPressed(player, input, id, flags);

		return originalPressed(player, input, id, flags);
	}

	bool __fastcall PlayerInputPressedProxy(void* player, int32_t input, MK12UE::FString* id, uint32_t flags)
	{
		const SdkHandlerList* handlers = Events::List(Events::Id::InputPressed);
		for (int32_t i = 0; i < handlers->count; i++)
		{
			int answer = ((SdkInputPressedType*)handlers->items[i].function)(player, input, id, flags, handlers->items[i].context);
			if (answer != SDK_PASS)
				return answer != 0;
		}

		return originalPressed(player, input, id, flags);
	}

	void __fastcall PlayerInputUpdateProxy(MK12::FPlayerInput* input, void* sample)
	{
		originalUpdate(input, sample);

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

		MK12::PlayerInputPressed = (MK12::PlayerInputPressedType*)inputStart;
		if (!inputStart || !GamePatcher->ProxyFunctionAt(inputStart, PlayerInputPressedProxy, &originalPressed, "PlayerInputPressed"))
			printfWarning("Couldn't hook button presses, the screen behind a message box may take them");

		uint64_t updateStart = GamePatcher->ResolvePattern(PatternsMgr->pPlayerInputUpdate, "PlayerInputUpdate");
		MK12::PlayerInputUpdate = (MK12::PlayerInputUpdateType*)updateStart;
		if (!updateStart || !GamePatcher->ProxyFunctionAt(updateStart, PlayerInputUpdateProxy, &originalUpdate, "PlayerInputUpdate"))
			printfWarning("Couldn't hook input updates, message box buttons may not respond to keyboard or controller");
	}
}
