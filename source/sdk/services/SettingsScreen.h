#pragma once
#include "sdk/game/mk12.h"

namespace SettingsScreen {
	typedef void			(ScreenCallbackType)();
	typedef MK12::FString*	(VersionTextType)(MK12::FString* gameVersion);
	typedef void			(FooterBuiltType)(MK12::USettingsScreen* screen, MK12::TArray<MK12::FText>* labels, void* focusedRow, MK12::TArray<uint8_t>* bits);
}

struct SdkSettingsTab {
	MK12::SettingsScreenStepType*		onPagesBuilt;
	MK12::SettingsCopyTabsType*			copyTabs;
	SettingsScreen::VersionTextType*	versionText;
	SettingsScreen::ScreenCallbackType*	onScreenOpened;
	SettingsScreen::ScreenCallbackType*	onScreenClosed;
	SettingsScreen::FooterBuiltType*	onFooterBuilt;
};

namespace SettingsScreen {
	void SetTab(const SdkSettingsTab* tab);
	bool HasRunHook();
	bool Hook();
}
