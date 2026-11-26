#pragma once
#include "mk12.h"

// We hook into an existing action and then we make it load our code instead.
// But first we clone it so that the old entry isn't gone.
namespace MenuActions {
	typedef void (Callback)();
	struct Wrap {
		Callback*	Before;
		Callback*	After;
	};

	void** VTable(void* Action, const Wrap* With);
	bool Clone(void* Action, const Wrap* With, MK12::FMenuEntryCallback& Out);
	bool IsOurs(void* Action); // It runs through one of our vtables
}
