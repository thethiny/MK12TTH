#include "mk12hook.h"

#include "../sdk/core/Events.h"
#include "../sdk/core/Features.h"
#include "../sdk/core/HookInfo.h"
#include "../sdk/game/AGBinary.h"
#include "../sdk/mk1hook/sdk.h"
#include "../sdk/optional/Announcer.h"
#include "../sdk/optional/OnlineIds.h"
#include "../sdk/optional/AttractMode.h"
#include "../sdk/patch/GamePatchManager.h"
#include "../sdk/services/Input.h"
#include "../sdk/services/PakMods.h"
#include "../sdk/services/MainMenu.h"
#include "../sdk/services/GameState.h"
#include "../sdk/services/GameToast.h"
#include "../sdk/services/PauseMenu.h"
#include "../sdk/services/EngineConfig.h"
#include "../sdk/services/GameMessageBox.h"
#include "ModMenu.h"
#include "FloydFight.h"
#include "FloydTower.h"
#include "ModSettings.h"
#include "FloydTowerAlert.h"

HookMetadata::CheatsStruct			HookMetadata::sCheatsStruct;
HookMetadata::LibMapsStruct			HookMetadata::sLFS;
HookMetadata::FloydCluesInfo		HookMetadata::CurrentFloydInfo;
HookMetadata::TacoTowerInfo			HookMetadata::CurrentTacoInfo;

namespace HookMetadata {
	HHOOK KeyboardProcHook = nullptr;
	HMODULE CurrentDllModule = NULL;
	HANDLE Console = NULL;
};