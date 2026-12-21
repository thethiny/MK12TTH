#include "sdk/game/mkutils.h"
#include "Text.h"

#include "sdk/core/Events.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"

namespace Text {
	static MK12::FindTextType*	originalFindText			= nullptr;
	static MK12::FindTextType*	originalFindTextPlatform	= nullptr;

	MK12UE::FText* GameFindText(MK12UE::FText* out, const wchar_t* table, const wchar_t* key)
	{
		if (!originalFindText)
			return MK12::FindText(out, table, key);

		return originalFindText(out, table, key);
	}

	bool FindHandlerText(MK12UE::FText* out, const wchar_t* table, const wchar_t* key)
	{
		const SdkHandlerList* handlers = Events::List(Events::Id::FindText);
		for (int32_t i = 0; i < handlers->count; i++)
		{
			if (((SdkFindTextType*)handlers->items[i].function)(out, table, key, handlers->items[i].context))
				return true;
		}

		return false;
	}

	MK12UE::FText* __fastcall FindTextProxy(MK12UE::FText* out, const wchar_t* table, const wchar_t* key)
	{
		if (FindHandlerText(out, table, key))
			return out;

		return originalFindText(out, table, key);
	}

	MK12UE::FText* __fastcall FindTextPlatformProxy(MK12UE::FText* out, const wchar_t* table, const wchar_t* key)
	{
		if (FindHandlerText(out, table, key))
			return out;

		return originalFindTextPlatform(out, table, key);
	}

	bool Hook(uint64_t findTextStart, uint64_t findTextPlatformStart)
	{
		MK12::FindTextPlatform = (MK12::FindTextType*)findTextPlatformStart;
		return GamePatcher->ProxyFunctionAt(findTextStart, FindTextProxy, &originalFindText, "FindText")
			&& GamePatcher->ProxyFunctionAt(findTextPlatformStart, FindTextPlatformProxy, &originalFindTextPlatform, "FindTextPlatform");
	}
}
