#pragma once
#include "sdk/core/TTHSDK.h"
#include "sdk/game/mk12.h"
#include <string>
#include <vector>
#include <cstdint>

namespace ModSettings {
	void Init(bool withMods);
	const TTHMenu* PluginMenu();
	void SetOwnMenu(bool isOpen);
	void SetModVersion(const char* version);
	const std::wstring& ModVersion();
	MK12UE::FString* VersionText(MK12UE::FString* gameVersion);
	bool IsReady();
	bool IsAvailable();
	bool HasOwnMenu();

	void OnPagesBuilt(MK12::USettingsScreen* screen);
	void CopyTabs(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB);
	bool FindText(MK12UE::FText* out, const wchar_t* table, const wchar_t* key);
	bool ToClipboard(const std::wstring& text);

	void OnScreenOpened();
	void OnScreenClosed();

	void OnFooterBuilt(MK12::USettingsScreen* screen, MK12UE::TArray<MK12UE::FText>* labels, void* focusedRow, MK12UE::TArray<uint8_t>* bits);
	void OnInputUpdate(MK12::FPlayerInput* input);

	struct OverlayRow {
		const void*					id = nullptr;
		std::string					szTitle;
		std::string					szValue;
		std::string					szText;
		std::vector<std::string>	choices;
		int32_t						picked = -1;
		bool						isCategory = false;
		bool						isAction = false;
	};
	struct OverlayPage {
		std::string						szTitle;
		std::vector<OverlayRow>			rows;
	};
	std::vector<OverlayPage> OverlayPages();
	void OverlayPick(const void* id, int32_t choice);
	void OverlayPress(const void* id);

	bool HasInGameRows();
	void OnPausePanelSetUp(MK12::USettingsScreen* screen);

	void Tick();
	bool Hook();
}
