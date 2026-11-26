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

	void Init(bool bWithMods);
	void SetOwnMenu(bool bOpen);
	void SetModVersion(const char* Version);
	const std::wstring& ModVersion();
	MK12::FString* VersionText(MK12::FString* GameVersion);
	bool IsReady();
	bool IsAvailable();
	bool HasOwnMenu();

	void OnPagesBuilt(MK12::USettingsScreen* Screen);
	void CopyTabs(void* Out, MK12::FSettingsTab* Tabs, int32_t Count, int32_t ExtraA, int32_t ExtraB);
	bool FindText(MK12::FText* Out, const wchar_t* Table, const wchar_t* Key);

	void OnScreenOpened();
	void OnScreenClosed();

	void OnFooterBuilt(MK12::USettingsScreen* Screen, MK12::TArray<MK12::FText>* Labels, void* FocusedRow, MK12::TArray<uint8_t>* Bits);
	void OnInputUpdate(MK12::FPlayerInput* Input);

	struct OverlayRow {
		const void*					Id = nullptr;
		std::string					Title;
		std::string					Value;
		std::string					Text;
		std::vector<std::string>	Choices;
		int32_t						Picked = -1;
		bool						bCategory = false;
		bool						bAction = false;
	};
	struct OverlayPage {
		std::string					Title;
		std::vector<OverlayRow>		Rows;
	};
	std::vector<OverlayPage> OverlayPages();
	void OverlayPick(const void* Id, int32_t Choice);
	void OverlayPress(const void* Id);

	bool HasInGameRows();
	void OnPausePanelSetUp(MK12::USettingsScreen* Screen);

	void Tick();
}
