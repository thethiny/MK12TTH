#include "sdk/game/mkutils.h"
#include "PauseMenu.h"

#include "sdk/core/Events.h"
#include "sdk/core/HookInfo.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"
#include "sdk/settings/eSettingsManager.h"
#include "GameState.h"
#include <cwchar>
#include <cstring>

namespace PauseMenu {
	const SdkPausePage* Page = nullptr;
	static MK12::PauseCloseType* originalClose = nullptr;

	constexpr const wchar_t*	PANEL_CLASS			= L"/Game/Disk/Shared/UI/UISettings/PauseGenericSettings.PauseGenericSettings_C"; // Did not find a way to dynamically retrieve this
	static uint32_t				panelEnabled		= 0; // 0x40
	static uint32_t				panelVoiceChatPage	= 0; // 0x41, the page setup passes its settings screen mode 3 (Voice Chat) when set, else 2 (Control Settings)
	static uint32_t				panelKeepScreen		= 0; // 0x42
	static int					slotGetTab			= 0; // 0x280 / 8
	constexpr int				SLOT_CLONE			= 8;
	constexpr int32_t			KontrolsOrder		= 49;
	static void* const			ANY_PACKAGE			= (void*)-1;

	typedef void(__fastcall CloneType)(void* self, MK12::FMenuEntryCallback* destination);
	typedef MK12::FSettingsTab*(__fastcall GetTabType)(void* self, MK12::FSettingsTab* out);

	static void*	panelClass		= nullptr;
	static bool		panelClassTried	= false;
	static void*	pauseScreen		= nullptr;
	static void*	ourPanel		= nullptr;

	void Forget()
	{
		pauseScreen = nullptr;
		ourPanel = nullptr;
	}

	bool IsReady()
	{
		return panelClass && MK12::StaticConstructObject && MK12::TransientPackage && MK12::GrowPauseEntries && MK12::GameAlloc
			&& MK12::PanelHolderConstruct && MK12::MenuEntryConstruct && MK12::SettingsTabConstruct && MK12::SettingsTabDestruct;
	}

	void LoadPanelClass()
	{
		if (panelClassTried || !GameState::IsMainMenuUp() || !MK12::StaticFindObject || !MK12::StaticLoadObject)
			return;

		panelClassTried = true;

		void* anyClass = MK12::StaticFindObject(nullptr, ANY_PACKAGE, L"/Script/CoreUObject.Object", false);
		void* loadedClass = nullptr;
		if (anyClass)
			loadedClass = MK12::StaticLoadObject(anyClass, nullptr, PANEL_CLASS, nullptr, 0, nullptr, true, nullptr);

		if (loadedClass && MK12::KeepLoaded(loadedClass))
			panelClass = loadedClass;
		else
			printfWarning("Pause Menu: No MOD SETTINGS in the pause menu (its panel didn't load)");
	}

	int32_t FindKontrols(MK12UE::TArray<MK12::FPauseEntry>* entries)
	{
		for (int32_t i = 0; i < entries->ElementsCount; i++)
		{
			MK12UE::TArray<MK12::FMenuEntry>* labels = &entries->Data[i].Tab.Entries;
			if (labels->ElementsCount == 1 && labels->Data[0].Key.Data && !wcscmp(labels->Data[0].Key.Data, AfterKey) && entries->Data[i].PanelHolder)
				return i;
		}

		return -1;
	}

	void* MakePanel()
	{
		MK12UE::FConstructObjectParams params = {};
		params.Class = panelClass;
		params.Outer = MK12::TransientPackage();
		char* panel = (char*)MK12::StaticConstructObject(&params);
		if (!panel)
			return nullptr;

		panel[panelEnabled] = 1;
		panel[panelVoiceChatPage] = 0; // Control Settings, as the game builds this page offline; only online matches set 1
		panel[panelKeepScreen] = 0;
		return panel;
	}

	bool MakeLabel(void* panel, MK12::FMenuEntry* label)
	{
		MK12::FSettingsTab tab = {};
		((GetTabType*)(*(void***)panel)[slotGetTab])(panel, &tab);

		bool made = false;

		if (tab.Entries.ElementsCount == 1 && tab.Entries.Data[0].OnPick)
		{
			MK12::FMenuEntry* source = &tab.Entries.Data[0];

			MK12::FMenuEntryCallback onPick;
			((CloneType*)(*(void***)source->OnPick)[SLOT_CLONE])(source->OnPick, &onPick);
			if (onPick.Instance)
			{
				MK12::MenuEntryConstruct(label, HookInfo.szPauseEntry, &onPick);
				label->bLocalized = false;
				label->FlagsA = source->FlagsA;
				label->FlagsB = source->FlagsB;
				made = true;
			}
		}

		MK12::SettingsTabDestruct(&tab);
		return made;
	}

	void OnEntriesCollected(MK12UE::TArray<MK12::FPauseEntry>* entries)
	{
		Forget();

		if (!entries || !IsReady() || GameState::IsOnline() || !Page || !Page->hasRows())
			return;

		void* screen = (char*)entries - MK12::PauseEntriesOffset;

		void* panel = MakePanel();

		MK12::FMenuEntry label = {};
		if (!panel || !MakeLabel(panel, &label))
			return;

		void* memory = MK12::GameAlloc(MK12::PanelHolderSize);
		if (!memory)
			return;

		void* holder = MK12::PanelHolderConstruct(memory, panel);
		if (!holder)
			return;

		MK12::FPauseEntry ours = {};
		MK12::SettingsTabConstruct(&ours.Tab, &label, KontrolsOrder);
		ours.PanelHolder = holder;

		int32_t kontrols = FindKontrols(entries);

		int32_t old = entries->ElementsCount++;

		if (entries->ElementsCount > entries->Size)
			MK12::GrowPauseEntries(entries, old);

		int32_t at = kontrols + 1;
		memmove(&entries->Data[at + 1], &entries->Data[at], (size_t)(old - at) * sizeof(MK12::FPauseEntry));
		memcpy(&entries->Data[at], &ours, sizeof(ours));
		pauseScreen = screen;
		ourPanel = panel;

		if (SettingsMgr->ShouldLog(Log::Debug))
			printf("Pause Menu: MOD SETTINGS added %s\n", kontrols >= 0 ? "after KONTROLS" : "first");
	}

	void OnPanelSetUp(MK12::USettingsScreen* screen, void* player, int64_t mode)
	{
		if (!screen || !ourPanel || ((MK12UE::UObjectBase*)screen)->OuterPrivate != ourPanel) // 0x20
			return;

		if (Page)
			Page->onPanelSetUp(screen);

		if (SettingsMgr->ShouldLog(Log::Debug))
			printf("Pause Menu: MOD SETTINGS panel set up\n");
	}

	void OnPauseClosed(void* pause)
	{
		if (!pause || pause != pauseScreen)
			return;

		if (SettingsMgr->ShouldLog(Log::Debug))
			printf("Pause Menu: the pause menu with our entry closed\n");

		Forget();
	}

	void Tick()
	{
		LoadPanelClass();

		if (pauseScreen && (GameState::IsLoading() || GameState::IsMainMenuUp()))
			Forget();
	}

	void SetPage(const SdkPausePage* page)
	{
		Page = page;
	}

	void PauseMenuTick(void*)
	{
		Tick();
	}

	void __fastcall PauseCloseProxy(void* pause)
	{
		OnPauseClosed(pause);
		originalClose(pause);
	}

	void __fastcall PauseCollectEntriesProxy(void* source, void* player, MK12UE::TArray<MK12::FPauseEntry>* out)
	{
		MK12::PauseCollectEntries(source, player, out);
		OnEntriesCollected(out);
	}

	void __fastcall PausePanelPageSetupProxy(MK12::USettingsScreen* screen, void* player, int64_t mode)
	{
		MK12::PausePanelPageSetup(screen, player, mode);
		OnPanelSetUp(screen, player, mode);
	}

	bool Hook()
	{
		Events::AddHandler(Events::Id::FrameTick, (void*)PauseMenuTick, nullptr, Events::Priority::PauseMenu);
		uint64_t patAddr;

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pGrowPauseEntries, "GrowPauseEntries");
		if (patAddr)
			MK12::GrowPauseEntries = (MK12::GrowPauseEntriesType*)ProcessPatch::ResolveDestination(patAddr + 32);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pPanelHolder, "PanelHolder");
		if (patAddr && *(uint8_t*)(patAddr + 20) == 0xB9 && *(uint8_t*)(patAddr + 25) == 0xE8 && *(uint8_t*)(patAddr + 41) == 0xE8)
		{
			MK12::PanelHolderSize = *(uint32_t*)(patAddr + 21); // mov ecx, 18h // 0x18
			MK12::GameAlloc = (MK12::GameAllocType*)ProcessPatch::ResolveDestination(patAddr + 25);
			MK12::PanelHolderConstruct = (MK12::PanelHolderConstructType*)ProcessPatch::ResolveDestination(patAddr + 41);
		}

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pPauseSelectedIndex, "PauseSelectedIndex");
		if (patAddr)
		{
			MK12::PauseSelectedIndex = (MK12::PauseSelectedIndexType*)ProcessPatch::ResolveDestination(patAddr + 12);
			MK12::PauseEntriesOffset = (uint32_t)ProcessPatch::GetMemberOffset(patAddr + 20); // mov rax, [rbx+240h] // 0x240
		}

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pPauseGetTab, "PauseGetTab");
		if (patAddr)
		{
			MK12::PanelHolderObjectOffset = (uint32_t)ProcessPatch::GetMemberOffset(patAddr); // mov rcx, [rax+10h] // 0x10
			slotGetTab = ProcessPatch::GetVTableIndex(patAddr + 16); // call [rax+280h] // 0x280
		}

		if (!MK12::StaticFindObject)
			MK12::StaticFindObject = (MK12::StaticFindObjectType*)GamePatcher->ResolvePattern(PatternsMgr->pStaticFindObject, "StaticFindObject");

		if (!MK12::StaticLoadObject)
			MK12::StaticLoadObject = (MK12::StaticLoadObjectType*)GamePatcher->ResolvePattern(PatternsMgr->pStaticLoadObject, "StaticLoadObject");

		if (!MK12::StaticConstructObject)
			MK12::StaticConstructObject = (MK12::StaticConstructObjectType*)GamePatcher->ResolvePattern(PatternsMgr->pStaticConstructObject, "StaticConstructObject");

		if (!MK12::ObjectArray && (patAddr = GamePatcher->ResolvePattern(PatternsMgr->pObjectArray, "ObjectArray")))
			MK12::ObjectArray = (void*)ProcessPatch::ResolveDestination(patAddr + 13, 3, 7, 4);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pTransientPackageCall, "TransientPackageCall");
		if (patAddr && *(uint8_t*)patAddr == 0xE8)
			MK12::TransientPackage = (MK12::TransientPackageType*)ProcessPatch::ResolveDestination(patAddr);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pPauseSettingsEnabled, "PauseSettingsEnabled");
		if (patAddr)
			panelEnabled = (uint32_t)ProcessPatch::GetMemberOffset(patAddr); // cmp byte ptr [rcx+40h], 0 // 0x40

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pPauseSettingsKeepScreen, "PauseSettingsKeepScreen");
		if (patAddr)
			panelKeepScreen = (uint32_t)ProcessPatch::GetMemberOffset(patAddr); // movzx edx, byte ptr [rsi+42h] // 0x42

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pPausePanelPageSetup, "PausePanelPageSetup");
		if (patAddr)
			panelVoiceChatPage = (uint32_t)ProcessPatch::GetMemberOffset(patAddr - 13); // cmp byte ptr [rsi+41h], dil // 0x41

		uint64_t closeStart = GamePatcher->ResolvePattern(PatternsMgr->pPauseClose, "PauseClose");
		MK12::PauseClose = (MK12::PauseCloseType*)closeStart;
		bool isPause = MK12::GrowPauseEntries && MK12::GameAlloc && MK12::PanelHolderConstruct && MK12::PanelHolderSize && MK12::PauseEntriesOffset && slotGetTab && MK12::StaticFindObject
		              && panelEnabled && panelVoiceChatPage && panelKeepScreen
		              && MK12::StaticLoadObject && MK12::StaticConstructObject && MK12::ObjectArray && MK12::TransientPackage
		              && closeStart && GamePatcher->ProxyFunctionAt(closeStart, PauseCloseProxy, &originalClose, "PauseClose")
		              && GamePatcher->ProxyByPattern(PatternsMgr->pPausePanelPageSetup, "PausePanelPageSetup", 13,
				PausePanelPageSetupProxy, &MK12::PausePanelPageSetup, PATCH_CALL)
		              && GamePatcher->ProxyByPattern(PatternsMgr->pPauseCollectEntries, "PauseCollectEntries", 8,
				PauseCollectEntriesProxy, &MK12::PauseCollectEntries, PATCH_CALL);
		return isPause;
	}
}
