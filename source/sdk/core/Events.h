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

typedef void (SdkNotifyFn)(void* context);

namespace Events {
	enum class Id : int32_t {
		FrameTick,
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

	bool Add(Id which, void* function, void* context, int32_t priority);
	const SdkHandlerList* List(Id which);
	void Notify(Id which);
}
