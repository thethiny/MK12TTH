#include "sdk/game/mkutils.h"
#include "SettingsScreen.h"

#include "sdk/core/HookInfo.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"
#include "Text.h"
#include "MainMenu.h"
#include "PauseMenu.h"

namespace SettingsScreen {
	const SdkSettingsTab* Tab = nullptr;
	static MK12::SettingsRunType* originalRun = nullptr;

	bool HasRunHook()
	{
		return originalRun != nullptr;
	}

	void SetTab(const SdkSettingsTab* tab)
	{
		Tab = tab;
	}

	__int64 __fastcall SettingsBuildTabsProxy(MK12::USettingsScreen* screen, bool isOnline)
	{
		if (Tab && Tab->onPagesBuilt)
			Tab->onPagesBuilt(screen);

		return MK12::SettingsBuildTabs(screen, isOnline);
	}

	void __fastcall SettingsCopyTabsProxy(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB)
	{
		if (Tab && Tab->copyTabs)
			Tab->copyTabs(out, tabs, count, extraA, extraB);
		else
			MK12::SettingsCopyTabs(out, tabs, count, extraA, extraB);
	}

	void __fastcall SettingsRunProxy(void* screen, void* player, int64_t mode)
	{
		if (Tab && Tab->onScreenOpened)
			Tab->onScreenOpened();

		originalRun(screen, player, mode);

		if (Tab && Tab->onScreenClosed)
			Tab->onScreenClosed();
	}

	__int64 __fastcall FooterBuildProxy(MK12::USettingsScreen* screen, MK12UE::TArray<MK12UE::FText>* labels, void* focusedRow, bool narrate, MK12UE::TArray<uint8_t>* bits)
	{
		__int64 result = MK12::FooterBuild(screen, labels, focusedRow, narrate, bits);

		if (!narrate && Tab && Tab->onFooterBuilt)
			Tab->onFooterBuilt(screen, labels, focusedRow, bits);

		return result;
	}

	MK12UE::FString* __fastcall SettingsVersionTextProxy()
	{
		MK12UE::FString* gameVersion = MK12::SettingsVersionText();
		if (!Tab || !Tab->versionText)
			return gameVersion;

		return Tab->versionText(gameVersion);
	}

	void __fastcall MainMenuCopyTabsProxy(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB)
	{
		MainMenu::CopyTabs(out, tabs, count, extraA, extraB);
	}

	bool Hook()
	{
		uint64_t patAddr;

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pMenuEntryConstruct, "MenuEntryConstruct");
		if (patAddr)
			MK12::MenuEntryConstruct = (MK12::MenuEntryConstructType*)ProcessPatch::ResolveDestination(patAddr);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pSettingsTabConstruct, "SettingsTabConstruct");
		if (patAddr)
			MK12::SettingsTabConstruct = (MK12::SettingsTabConstructType*)ProcessPatch::ResolveDestination(patAddr + 7);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pSettingsTabDestruct, "SettingsTabDestruct");
		if (patAddr)
			MK12::SettingsTabDestruct = (MK12::SettingsTabDestructType*)ProcessPatch::ResolveDestination(patAddr + 4);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pGrowArray, "GrowArray");
		if (patAddr)
			MK12::GrowArray = (MK12::GrowArrayType*)ProcessPatch::ResolveDestination(patAddr + 3);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pStringReserve, "StringReserve");
		if (patAddr)
			MK12::StringReserve = (MK12::StringReserveType*)ProcessPatch::ResolveDestination(patAddr + 12);

		uint64_t findTextPlatformStart = GamePatcher->ResolvePattern(PatternsMgr->pFindTextPlatform, "FindTextPlatform");

		uint64_t findTextStart = (uint64_t)MK12::FindText;

		if (!MK12::MenuEntryConstruct || !MK12::SettingsTabConstruct || !MK12::SettingsTabDestruct || !MK12::GrowArray
		   || !MK12::StringReserve || !findTextPlatformStart || !findTextStart
		)
		{
			printfError("Mod Settings not working!");
			return false;
		}

		if (!GamePatcher->ProxyByPattern(PatternsMgr->pSettingsCopyTabs, "SettingsCopyTabs", 8,
				SettingsCopyTabsProxy, &MK12::SettingsCopyTabs, PATCH_CALL)
		   || !GamePatcher->ProxyByPattern(PatternsMgr->pSettingsBuildTabs, "SettingsBuildTabs", 0,
				SettingsBuildTabsProxy, &MK12::SettingsBuildTabs, PATCH_CALL)
		   || !Text::Hook(findTextStart, findTextPlatformStart)
		)
		{
			printfError("Mod Settings not working!");
			return false;
		}

		MK12::MemoryFree = (MK12::MemoryFreeType*)GamePatcher->ResolvePattern(PatternsMgr->pMemoryFree, "MemoryFree");
		if (!MK12::MemoryFree || !GamePatcher->ProxyByPattern(PatternsMgr->pMainMenuCopyTabs, "MainMenuCopyTabs", 9, MainMenuCopyTabsProxy, &MK12::MainMenuCopyTabs, PATCH_CALL))
			printfWarning("Main menu hook failed, no %ls entry but the Settings tab still works", HookInfo.szMainMenuEntry);

		if (!GamePatcher->ProxyByPattern(PatternsMgr->pSettingsVersionText, "SettingsVersionText", 9,
				SettingsVersionTextProxy, &MK12::SettingsVersionText, PATCH_CALL)
		)
			printfWarning("Version text hook failed, showing the game's version");

		uint64_t runStart = GamePatcher->ResolvePattern(PatternsMgr->pSettingsRun, "SettingsRun");
		MK12::SettingsRun = (MK12::SettingsRunType*)runStart;
		if (!runStart || !GamePatcher->ProxyFunctionAt(runStart, SettingsRunProxy, &originalRun, "SettingsRun"))
			printfWarning("Settings run hook failed, restart prompt shows in the menu");

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pSettingsPageSwitch, "SettingsPageSwitch");
		if (patAddr && *(uint8_t*)(patAddr + 5) == 0xE8 && *(uint8_t*)(patAddr + 19) == 0xE8 && *(uint8_t*)(patAddr + 64) == 0xE8)
		{
			MK12::SettingsUnfocusRow = (MK12::SettingsScreenStepType*)ProcessPatch::ResolveDestination(patAddr + 5);
			MK12::SettingsShowPage = (MK12::SettingsScreenStepType*)ProcessPatch::ResolveDestination(patAddr + 19);
			MK12::SettingsRefreshFooter = (MK12::SettingsScreenStepType*)ProcessPatch::ResolveDestination(patAddr + 64);

			if (*(uint8_t*)(patAddr + 56) == 0xE8)
				MK12::SettingsFocusRows = (MK12::SettingsFocusRowsType*)ProcessPatch::ResolveDestination(patAddr + 56);
		}

		if (!MK12::SettingsUnfocusRow)
			printfWarning("Page switch not found, no SECTION rows");

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pPromptText, "PromptText");
		if (patAddr && *(uint8_t*)(patAddr + 12) == 0xE8)
			MK12::PromptText = (MK12::PromptTextType*)ProcessPatch::ResolveDestination(patAddr + 12);

		if (!MK12::PromptText || !MK12::Realloc || !GamePatcher->ProxyByPattern(PatternsMgr->pFooterBuild, "FooterBuild", 0, FooterBuildProxy, &MK12::FooterBuild, PATCH_CALL))
			printfWarning("Footer hook failed, no COPY button");

		if (!PauseMenu::Hook())
			printfWarning("Pause menu hook failed, no MOD SETTINGS there");

		printfSuccess("Mod Settings On");
		return true;
	}
}
