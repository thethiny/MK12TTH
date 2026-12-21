#pragma once
#include <cstdint>

#define TTH_SDK_VERSION		1

namespace MK12TTH {
	struct SDK {
		uint32_t		version;
		const char*		szHostName;
		const char*		szHostVersion;
	};
}

struct TTHPluginNeed {
	const char*		szId;
	const char*		szMinVersion;
};

typedef bool	(TTHStartType)(const char** failure);

struct TTHPluginInfo {
	const char*				szId;
	const char*				szName;
	const char*				szVersion;
	const char*				szAuthor;
	const TTHPluginNeed*	needs;
	int32_t					needCount;
	TTHStartType*			start;
};

typedef bool	(TTHRegisterType)(const MK12TTH::SDK* sdk, TTHPluginInfo* info);
typedef uint32_t	(TTHSdkVersionType)();

#ifdef TTH_PLUGIN
extern "C" __declspec(dllexport) inline uint32_t TTHSdkVersion()
{
	return TTH_SDK_VERSION;
}
#endif
