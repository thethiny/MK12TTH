#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace MK12 {
	class USettingsScreen;
	struct FSettingsTab;
	class FText;
	class FString;
	struct FPlayerInput;
	template <typename T>
	class TArray;
}

namespace ModSettings {
	constexpr const wchar_t* TabKey = L"MK12TTH";
	constexpr int32_t TabOrder = 90;

	void Init(bool withMods);
	void SetOwnMenu(bool isOpen);
	void SetModVersion(const char* version);
	const std::wstring& ModVersion();
	MK12::FString* VersionText(MK12::FString* gameVersion);
	bool IsReady();
	bool IsAvailable();
	bool HasOwnMenu();

	void OnPagesBuilt(MK12::USettingsScreen* screen);
	void CopyTabs(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB);
	bool FindText(MK12::FText* out, const wchar_t* table, const wchar_t* key);

	void OnScreenOpened();
	void OnScreenClosed();

	void OnFooterBuilt(MK12::USettingsScreen* screen, MK12::TArray<MK12::FText>* labels, void* focusedRow, MK12::TArray<uint8_t>* bits);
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
}
