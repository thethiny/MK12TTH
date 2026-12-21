#define TTH_PLUGIN
#include "sdk/core/TTHSDK.h"
#include <Windows.h>

bool Start(const char** failure)
{
	return true;
}

extern "C" __declspec(dllexport) bool TTHRegister(const MK12TTH::SDK* sdk, TTHPluginInfo* info)
{
	info->szName = "Example Base";
	info->szVersion = "1.0.0";
	info->szAuthor = "thethiny";
	info->start = Start;
	return true;
}
