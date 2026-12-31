#include "MenuActions.h"

#include <cstring>

namespace MenuActions {
	constexpr int VTABLE_SLOTS		= 11;
	constexpr int SLOT_CLONE		= 8;	// (self, destination callback)
	constexpr int SLOT_RUN			= 9;	// (self, context)
	constexpr int SLOT_RUN_PICKED	= 10;	// (self, context), what a pick calls
	constexpr int MAX_HOOKED		= 32;	// One per game action and hooks pair

	typedef void (__fastcall CloneType)(void* self, MK12::FMenuEntryCallback* destination);
	typedef __int64 (__fastcall RunType)(void* self, void* context);

	struct HookedAction {
		void**				lpGameVTable;					// The game action's vtable
		const ActionHooks*	Hooks;
		void*				vTableCopy[VTABLE_SLOTS + 1];	// Our vtable clone, with the type info before it
		CloneType*			gameClone;
		RunType*			gameRun;
		RunType*			gameRunPicked;
	};
	static HookedAction	HookedActions[MAX_HOOKED]; // Game thread only
	static int			hookedCount = 0;

	void** OwnVTable(HookedAction& hooked)
	{
		return &hooked.vTableCopy[1];
	}

	HookedAction* FindHooked(void* self)
	{
		void** vTable = *(void***)self;

		for (int i = 0; i < hookedCount; i++)
		{
			if (OwnVTable(HookedActions[i]) == vTable)
				return &HookedActions[i];
		}

		return nullptr;
	}

	void __fastcall OurClone(void* self, MK12::FMenuEntryCallback* destination)
	{
		HookedAction* hooked = FindHooked(self);
		hooked->gameClone(self, destination); // Clone the vtable

		if (destination && destination->Instance)
			*(void***)destination->Instance = OwnVTable(*hooked);
	}

	__int64 RunHooked(HookedAction* hooked, RunType* gameRun, void* self, void* context)
	{
		// A plugin's main menu entry is a new row whose pick action is cloned from the Settings row.
		// Running the game's action would open Settings too, so plugin entries replace it.
		if (hooked->Hooks->replacesGame)
		{
			if (hooked->Hooks->runBefore)
				hooked->Hooks->runBefore();

			if (hooked->Hooks->runAfter)
				hooked->Hooks->runAfter();

			return 0;
		}

		if (hooked->Hooks->runBefore)
			hooked->Hooks->runBefore();

		__int64 result = gameRun(self, context);

		if (hooked->Hooks->runAfter)
			hooked->Hooks->runAfter();

		return result;
	}

	__int64 __fastcall OurRun(void* self, void* context)
	{
		HookedAction* hooked = FindHooked(self);
		return RunHooked(hooked, hooked->gameRun, self, context);
	}

	__int64 __fastcall OurRunPicked(void* self, void* context)
	{
		HookedAction* hooked = FindHooked(self);
		return RunHooked(hooked, hooked->gameRunPicked, self, context);
	}

	bool IsOurs(void* action)
	{
		return action && FindHooked(action) != nullptr;
	}

	HookedAction* HookAction(void* action, const ActionHooks* hooks)
	{
		if (!action || !hooks)
			return nullptr;

		void** gameVTable = *(void***)action;

		for (int i = 0; i < hookedCount; i++)
		{
			if ((HookedActions[i].lpGameVTable == gameVTable || OwnVTable(HookedActions[i]) == gameVTable) && HookedActions[i].Hooks == hooks)
				return &HookedActions[i];
		}

		if (hookedCount == MAX_HOOKED)
			return nullptr;

		HookedAction& added = HookedActions[hookedCount++];
		added.lpGameVTable = gameVTable;
		added.Hooks = hooks;
		memcpy(added.vTableCopy, gameVTable - 1, sizeof(added.vTableCopy));
		added.gameClone = (CloneType*)gameVTable[SLOT_CLONE];
		added.gameRun = (RunType*)gameVTable[SLOT_RUN];
		added.gameRunPicked = (RunType*)gameVTable[SLOT_RUN_PICKED];

		void** table = OwnVTable(added);
		table[SLOT_CLONE] = (void*)OurClone;
		table[SLOT_RUN] = (void*)OurRun;
		table[SLOT_RUN_PICKED] = (void*)OurRunPicked;
		return &added;
	}

	void** VTable(void* action, const ActionHooks* hooks)
	{
		HookedAction* hooked = HookAction(action, hooks);
		if (!hooked)
			return nullptr;

		return OwnVTable(*hooked);
	}

	bool Clone(void* action, const ActionHooks* hooks, MK12::FMenuEntryCallback* out)
	{
		// hijack the game's vtable clone instead of the vtable itself
		HookedAction* hooked = HookAction(action, hooks);
		if (!hooked)
			return false;

		*out = MK12::FMenuEntryCallback();
		hooked->gameClone(action, out);
		if (!out->Instance)
			return false;

		*(void***)out->Instance = OwnVTable(*hooked);
		return true;
	}
}
