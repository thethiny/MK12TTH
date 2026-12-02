#include "../game/mkutils.h"

#include "../core/Events.h"
#include "../game/mk12.h"
#include "../patch/GamePatchManager.h"
#include "Text.h"

namespace Text {
	bool FindHandlerText(MK12::FText* out, const wchar_t* table, const wchar_t* key)
	{
		const SdkHandlerList* handlers = Events::List(Events::Id::FindText);
		for (int32_t i = 0; i < handlers->count; i++)
		{
			if (((SdkFindTextType*)handlers->items[i].function)(out, table, key, handlers->items[i].context))
				return true;
		}

		return false;
	}

	MK12::FText* __fastcall FindTextProxy(MK12::FText* out, const wchar_t* table, const wchar_t* key)
	{
		if (FindHandlerText(out, table, key))
			return out;

		return MK12::FindText(out, table, key);
	}

	MK12::FText* __fastcall FindTextPlatformProxy(MK12::FText* out, const wchar_t* table, const wchar_t* key)
	{
		if (FindHandlerText(out, table, key))
			return out;

		return MK12::FindTextPlatform(out, table, key);
	}

	bool Hook(uint64_t findTextStart, uint64_t findTextPlatformStart)
	{
		return GamePatcher->ProxyFunctionAt(findTextStart, FindTextProxy, &MK12::FindText, "FindText")
			&& GamePatcher->ProxyFunctionAt(findTextPlatformStart, FindTextPlatformProxy, &MK12::FindTextPlatform, "FindTextPlatform");
	}
}
