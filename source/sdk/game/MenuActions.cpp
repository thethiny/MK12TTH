#include "MenuActions.h"

#include <cstring>

namespace MenuActions {
	constexpr int VTABLE_SLOTS		= 11;
	constexpr int SLOT_CLONE		= 8;	// (self, destination callback)
	constexpr int SLOT_RUN			= 9;	// (self, context)
	constexpr int SLOT_RUN_PICKED	= 10;	// (self, context), what a pick calls
	constexpr int MAX_KINDS			= 32;	// Each action has an entry kind

	typedef void (__fastcall CloneType)(void* self, MK12::FMenuEntryCallback* destination);
	typedef __int64 (__fastcall RunType)(void* self, void* context);

	struct ActionKind {
		void**				lpGame;							// The game action's vtable
		const ActionWrap*	With;
		void*				withInfo[VTABLE_SLOTS + 1];		// Our vtable clone, with the type info before it
		CloneType*			clone;
		RunType*			run;
		RunType*			runPicked;
	};
	static ActionKind	Kinds[MAX_KINDS]; // Game thread only
	static int			kindCount = 0;

	void** Ours(ActionKind& of)
	{
		return &of.withInfo[1];
	}

	ActionKind* KindOf(void* self)
	{
		void** vTable = *(void***)self;

		for (int i = 0; i < kindCount; i++)
		{
			if (Ours(Kinds[i]) == vTable)
				return &Kinds[i];
		}

		return nullptr;
	}

	void __fastcall OurClone(void* self, MK12::FMenuEntryCallback* destination)
	{
		ActionKind* of = KindOf(self);
		of->clone(self, destination); // Clone the vtable

		if (destination && destination->Instance)
			*(void***)destination->Instance = Ours(*of);
	}

	__int64 RunWrapped(ActionKind* of, RunType* run, void* self, void* context)
	{
		if (of->With->before)
			of->With->before();

		__int64 result = run(self, context);

		if (of->With->after)
			of->With->after();

		return result;
	}

	__int64 __fastcall OurRun(void* self, void* context)
	{
		ActionKind* of = KindOf(self);
		return RunWrapped(of, of->run, self, context);
	}

	__int64 __fastcall OurRunPicked(void* self, void* context)
	{
		ActionKind* of = KindOf(self);
		return RunWrapped(of, of->runPicked, self, context);
	}

	bool IsOurs(void* action)
	{
		return action && KindOf(action) != nullptr;
	}

	ActionKind* KindFor(void* action, const ActionWrap* with)
	{
		if (!action || !with)
			return nullptr;

		void** game = *(void***)action;

		for (int i = 0; i < kindCount; i++)
		{
			if ((Kinds[i].lpGame == game || Ours(Kinds[i]) == game) && Kinds[i].With == with)
				return &Kinds[i];
		}

		if (kindCount == MAX_KINDS)
			return nullptr;

		ActionKind& added = Kinds[kindCount++];
		added.lpGame = game;
		added.With = with;
		memcpy(added.withInfo, game - 1, sizeof(added.withInfo));
		added.clone = (CloneType*)game[SLOT_CLONE];
		added.run = (RunType*)game[SLOT_RUN];
		added.runPicked = (RunType*)game[SLOT_RUN_PICKED];

		void** table = Ours(added);
		table[SLOT_CLONE] = (void*)OurClone;
		table[SLOT_RUN] = (void*)OurRun;
		table[SLOT_RUN_PICKED] = (void*)OurRunPicked;
		return &added;
	}

	void** VTable(void* action, const ActionWrap* with)
	{
		ActionKind* of = KindFor(action, with);
		if (!of)
			return nullptr;

		return Ours(*of);
	}

	bool Clone(void* action, const ActionWrap* with, MK12::FMenuEntryCallback* out)
	{
		// hijack the game's vtable clone instead of the vtable itself
		ActionKind* of = KindFor(action, with);
		if (!of)
			return false;

		*out = MK12::FMenuEntryCallback();
		of->clone(action, out);
		if (!out->Instance)
			return false;

		*(void***)out->Instance = Ours(*of);
		return true;
	}
}
