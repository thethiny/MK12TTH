#pragma once
#include "mk12.h"

// We hook into an existing action and then we make it load our code instead.
// But first we clone it so that the old entry isn't gone.
namespace MenuActions {
	typedef void (CallbackType)();
	struct ActionHooks {
		CallbackType*	runBefore;
		CallbackType*	runAfter;
		bool			replacesGame = false;	// Only runBefore and runAfter run; the game's own action is skipped
	};

	void** VTable(void* action, const ActionHooks* hooks);
	bool Clone(void* action, const ActionHooks* hooks, MK12::FMenuEntryCallback* out);
	bool IsOurs(void* Action); // It runs through one of our vtables
}
