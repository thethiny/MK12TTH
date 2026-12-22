#pragma once
#include <cstdint>

struct SdkHandler {
	void*			function;
	void*			context;
	int32_t			priority;
	const char*		szModule;
};

struct SdkHandlerList {
	int32_t			count;
	SdkHandler		items[1];
};

typedef void	(SdkNotifyType)(void* context);
typedef int		(SdkInputUpdateType)(void* input, void* context);
typedef int		(SdkInputPressedType)(void* player, int32_t input, void* id, uint32_t flags, void* context);
typedef int		(SdkFindTextType)(void* out, const wchar_t* table, const wchar_t* key, void* context);
typedef int		(SdkMountSkipType)(const wchar_t* pakPath, void* context);
typedef void*	(SdkNameSwapType)(void* name, void* context);

constexpr int SDK_PASS = -1;

namespace Events {
	enum class Id : int32_t {
		FrameTick,
		InputUpdate,
		InputPressed,
		FindText,
		MountSkip,
		ConfigLoaded,
		FightStart,
		NameSwap,
		MainMenuEntries,
		MainMenuBuilt,
		Count
	};

	namespace Priority {
		constexpr int32_t GameState			= 100;
		constexpr int32_t MessageBox		= 200;
		constexpr int32_t Toast				= 300;
		constexpr int32_t FloydTowerAlert	= 400;
		constexpr int32_t Profile			= 500;
		constexpr int32_t ModSettings		= 600;
		constexpr int32_t AttractMode		= 700;
		constexpr int32_t PauseMenu			= 800;
		constexpr int32_t Default			= 1000;
	}

	bool AddHandler(Id which, void* function, void* context, int32_t priority);
	bool AddHandlerFor(const char* module, Id which, void* function, void* context, int32_t priority);
	bool RemoveHandler(Id which, void* function, void* context);
	bool RemoveHandlerFor(const char* module, Id which, void* function, void* context);
	int RemoveAllHandlersFor(const char* module);
	const SdkHandlerList* List(Id which);
	void Notify(Id which);
}
