#pragma once
#include "mk12.h"

// We hook into an existing action and then we make it load our code instead.
// But first we clone it so that the old entry isn't gone.
namespace MenuActions {
	typedef void (CallbackType)();
	struct ActionWrap {
		CallbackType*	before;
		CallbackType*	after;
	};

	void** VTable(void* action, const ActionWrap* with);
	bool Clone(void* action, const ActionWrap* with, MK12::FMenuEntryCallback* out);
	bool IsOurs(void* Action); // It runs through one of our vtables
}
