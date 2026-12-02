#include "Events.h"

#include "../../utils/prettyprint.h"
#include "HookInfo.h"
#include <Windows.h>
#include <cstdlib>
#include <cstring>

namespace Events {
	SdkHandlerList empty = {};
	SdkHandlerList* volatile lists[(int)Id::Count];
	SRWLOCK writeLock = SRWLOCK_INIT;

	SdkHandlerList* NewList(int32_t count)
	{
		size_t size = sizeof(SdkHandlerList);
		if (count > 1)
			size += (count - 1) * sizeof(SdkHandler);

		SdkHandlerList* list = (SdkHandlerList*)calloc(1, size);
		if (list)
			list->count = count;

		return list;
	}

	const SdkHandlerList* List(Id which)
	{
		int index = (int)which;
		if (index < 0 || index >= (int)Id::Count || !lists[index])
			return &empty;

		return lists[index];
	}

	bool Add(Id which, void* function, void* context, int32_t priority)
	{
		int index = (int)which;
		if (!function || index < 0 || index >= (int)Id::Count)
			return false;

		AcquireSRWLockExclusive(&writeLock);
		const SdkHandlerList* old = List(which);

		bool added = false;
		bool twice = false;

		for (int32_t i = 0; i < old->count; i++)
		{
			if (old->items[i].function == function && old->items[i].context == context)
				twice = true;
		}

		SdkHandlerList* list = nullptr;
		if (!twice)
			list = NewList(old->count + 1);

		if (list)
		{
			int32_t at = 0;
			while (at < old->count && old->items[at].priority <= priority)
				at++;

			for (int32_t i = 0; i < at; i++)
				list->items[i] = old->items[i];

			list->items[at].function = function;
			list->items[at].context = context;
			list->items[at].priority = priority;
			list->items[at].szModule = HookInfo.szName;
			for (int32_t i = at; i < old->count; i++)
				list->items[i + 1] = old->items[i];

			InterlockedExchangePointer((PVOID volatile*)&lists[index], list);
			added = true;
		}

		ReleaseSRWLockExclusive(&writeLock);

		if (twice)
			printfError("A handler was added twice to event list %d, refused", index);

		return added;
	}

	void Notify(Id which)
	{
		const SdkHandlerList* handlers = List(which);
		for (int32_t i = 0; i < handlers->count; i++)
			((SdkNotifyType*)handlers->items[i].function)(handlers->items[i].context);
	}
}
