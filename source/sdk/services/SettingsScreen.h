#pragma once
#include "sdk/game/mk12.h"

namespace SettingsScreen {
	typedef void				(ScreenCallbackType)();
	typedef MK12UE::FString*	(VersionTextType)(MK12UE::FString* gameVersion);
	typedef void				(FooterBuiltType)(MK12::USettingsScreen* screen, MK12UE::TArray<MK12UE::FText>* labels, void* focusedRow, MK12UE::TArray<uint8_t>* bits);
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
