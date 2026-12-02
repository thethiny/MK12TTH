#pragma once
#include "sdk/core/Features.h"

namespace AppFeature {
	constexpr Features::Id ModSettings			= (Features::Id)((int)Features::Id::AppFirst + 0);
	constexpr Features::Id FightMetadata		= (Features::Id)((int)Features::Id::AppFirst + 1);
	constexpr Features::Id FightMetadataLog	= (Features::Id)((int)Features::Id::AppFirst + 2);
	constexpr Features::Id FloydTracking		= (Features::Id)((int)Features::Id::AppFirst + 3);
	constexpr Features::Id FloydTowerAlert		= (Features::Id)((int)Features::Id::AppFirst + 4);
	constexpr Features::Id FloydFight			= (Features::Id)((int)Features::Id::AppFirst + 5);
}
