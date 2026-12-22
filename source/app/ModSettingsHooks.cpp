#include "sdk/game/mkutils.h"

#include "sdk/core/Events.h"
#include "sdk/game/mk12.h"
#include "sdk/services/PauseMenu.h"
#include "sdk/services/SettingsScreen.h"
#include "ModMenu.h"
#include "ModSettings.h"

namespace ModSettings {
	void ModSettingsTick(void*)
	{
		Tick();
	}

	int ModSettingsInputUpdate(void* input, void*)
	{
		OnInputUpdate((MK12::FPlayerInput*)input);
		return 0;
	}

	int ModSettingsFindText(void* out, const wchar_t* table, const wchar_t* key, void*)
	{
		return FindText((MK12UE::FText*)out, table, key);
	}

	SdkSettingsTab OwnTab = {};
	SdkPausePage OwnPause = {};

	bool Hook()
	{
		printf("\n==ModSettingsHooks==\n");
		Events::AddHandler(Events::Id::FrameTick, (void*)ModSettingsTick, nullptr, Events::Priority::ModSettings);
		Events::AddHandler(Events::Id::InputUpdate, (void*)ModSettingsInputUpdate, nullptr, Events::Priority::ModSettings);
		Events::AddHandler(Events::Id::FindText, (void*)ModSettingsFindText, nullptr, Events::Priority::ModSettings);
		ModMenu::AddEntry();

		OwnTab.onPagesBuilt = OnPagesBuilt;
		OwnTab.copyTabs = CopyTabs;
		OwnTab.versionText = VersionText;
		OwnTab.onScreenOpened = OnScreenOpened;
		OwnTab.onScreenClosed = OnScreenClosed;
		OwnTab.onFooterBuilt = OnFooterBuilt;
		SettingsScreen::SetTab(&OwnTab);

		OwnPause.hasRows = HasInGameRows;
		OwnPause.onPanelSetUp = OnPausePanelSetUp;
		PauseMenu::SetPage(&OwnPause);

		return SettingsScreen::Hook();
	}
}
