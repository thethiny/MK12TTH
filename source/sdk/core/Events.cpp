#include "Events.h"

#include "utils/prettyprint.h"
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

	bool AddHandler(Id which, void* function, void* context, int32_t priority)
	{
		return AddHandlerFor(HookInfo.szName, which, function, context, priority);
	}

	bool AddHandlerFor(const char* module, Id which, void* function, void* context, int32_t priority)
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
			list->items[at].szModule = module;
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

	bool IsMatch(const SdkHandler& handler, const char* module, void* function, void* context)
	{
		if (strcmp(handler.szModule, module))
			return false;

		return !function || (handler.function == function && handler.context == context);
	}

	int RemoveMatchingHandlers(const char* module, Id which, void* function, void* context)
	{
		int index = (int)which;
		if (!module || index < 0 || index >= (int)Id::Count)
			return 0;

		AcquireSRWLockExclusive(&writeLock);
		const SdkHandlerList* old = List(which);

		int removed = 0;
		for (int32_t i = 0; i < old->count; i++)
		{
			if (IsMatch(old->items[i], module, function, context))
				removed++;
		}

		SdkHandlerList* list = nullptr;
		if (removed)
			list = NewList(old->count - removed);

		if (list)
		{
			int32_t at = 0;
			for (int32_t i = 0; i < old->count; i++)
			{
				if (!IsMatch(old->items[i], module, function, context))
					list->items[at++] = old->items[i];
			}

			InterlockedExchangePointer((PVOID volatile*)&lists[index], list);
		}

		ReleaseSRWLockExclusive(&writeLock);

		if (!list)
			return 0;

		return removed;
	}

	bool RemoveHandler(Id which, void* function, void* context)
	{
		return RemoveHandlerFor(HookInfo.szName, which, function, context);
	}

	bool RemoveHandlerFor(const char* module, Id which, void* function, void* context)
	{
		if (!function)
			return false;

		return RemoveMatchingHandlers(module, which, function, context) > 0;
	}

	int RemoveAllHandlersFor(const char* module)
	{
		int removed = 0;
		for (int i = 0; i < (int)Id::Count; i++)
			removed += RemoveMatchingHandlers(module, (Id)i, nullptr, nullptr);

		return removed;
	}

	void Notify(Id which)
	{
		const SdkHandlerList* handlers = List(which);
		for (int32_t i = 0; i < handlers->count; i++)
			((SdkNotifyType*)handlers->items[i].function)(handlers->items[i].context);
	}
}
