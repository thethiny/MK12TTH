#include "sdk/game/mkutils.h"
#include "ModSettings.h"

#include "sdk/core/Features.h"
#include "sdk/core/HookInfo.h"
#include "sdk/core/ModFiles.h"
#include "sdk/core/IniReader.h"
#include "sdk/core/StateFile.h"
#include "sdk/core/TTHPlugins.h"
#include "sdk/game/mk12.h"
#include "sdk/game/mk12_enums.h"
#include "sdk/optional/Announcer.h"
#include "sdk/optional/OnlineIds.h"
#include "sdk/optional/AttractMode.h"
#include "sdk/patch/GamePatchManager.h"
#include "sdk/services/PakMods.h"
#include "sdk/services/Mappings.h"
#include "sdk/services/GameState.h"
#include "sdk/services/GameToast.h"
#include "sdk/services/EngineConfig.h"
#include "sdk/services/VersionInfo.h"
#include "sdk/services/GameMessageBox.h"
#include "sdk/services/SettingsScreen.h"
#include "sdk/settings/eSettingsManager.h"
#include "utils/TextUtils.h"
#include "mk12hook.h"
#include "Changelog.h"
#include "FloydFight.h"
#include "FloydTower.h"
#include "AppFeatures.h"
#include "AppSettings.h"
#include "FloydTowerAlert.h"
#include <cwchar>
#include <string>
#include <vector>
#include <cwctype>
#include <algorithm>
#include <shellapi.h>

namespace ModSettings {
	constexpr ULONGLONG			RESTART_ASK_DELAY		= 1500;
	constexpr const wchar_t*	LIST_TEMPLATE_KEY		= L"RoundTimeTitle";
	constexpr const wchar_t*	CATEGORY_TEMPLATE_KEY	= L"FightSettingsCategory";
	constexpr const wchar_t*	LINK_TEMPLATE_KEYS[]	= { L"AdjustVideoSettings", L"GraphicsAutoconfig" };
	constexpr const wchar_t*	STEAM_RELAUNCH_URL		= L"steam://rungameid/1971870";

	constexpr const wchar_t*	DESCRIPTION_SUFFIX		= L"_desc"; // locres-style
	static const wchar_t*		PAGE_DESC_KEY			= HookText(L"%lsPageDesc", HookInfo.szTextKeyPrefix);

	// Game markup formats
	#define MK_BOLD(Text)		L"<FONT FACE=\"$BoldText\">" Text L"</font>"
	#define MK_RED_COLOR		L"#6d0a0a"
	#define MK_GREEN_COLOR		L"#1d5a1d"
	#define MK_RED(Text)		L"<FONT COLOR='" MK_RED_COLOR L"'>" Text L"</font>"
	#define MK_NEEDS(Text)		L"\n\n" MK_BOLD(L"Needs: ") Text
	#define MK_TURNS_ON(Text)	L"\n\n" MK_BOLD(L"Turns on: ") Text

	static const wchar_t* PAGE_DESC = HookText(L"Settings for the %ls mod, saved to %hs.\n\n" MK_BOLD(L"Most changes apply after a restart."), HookInfo.szWideName, ModFiles::Ini());

	struct ModListValue {
		const wchar_t*	szLabel;
		const char*		szIniValue;
		const wchar_t*	szDescription = L"";
	};

	struct ModOption;
	struct ModTab;
	typedef int32_t			(LiveGetType)(ModOption& option);
	typedef void			(LiveSetType)(ModOption& option, int32_t value);
	typedef bool			(SwitchGetType)(ModOption& option);
	typedef void			(SwitchSetType)(ModOption& option, bool isOn);
	typedef void			(OptionType)(ModOption& option);
	typedef void			(ActionType)();
	typedef std::wstring	(OptionTextType)(ModOption& option);
	typedef std::wstring	(TextType)();
	typedef void			(StatShowType)(ModOption& option, const FloydTowerAlert::FloydStats& stats);

	struct ModOption {
		const wchar_t*				szTitle;
		const wchar_t*				szDescription	= nullptr;
		const char*					szSection		= nullptr; // Null for category rows
		const char*					szKey			= nullptr;
		std::vector<ModListValue>	choices;
		int32_t						defaultValue	= 0;
		bool						needsRestart	= true;

		int32_t						value			= 0;
		int32_t						startValue		= 0;
		const char*					szIniFile		= ""; // Re-use from base like the IniLoader

		LiveGetType*				liveGet			= nullptr;
		LiveSetType*				liveSet			= nullptr;
		OptionType*					refresh			= nullptr;
		wchar_t						szInfoLabel[40]	= {};
		std::wstring				szInfoText;
		OptionType*					describe		= nullptr;
		ActionType*					action			= nullptr;
		OptionTextType*				copyValue		= nullptr;
		bool						isInGame		= false; // `true` to show in pause menu

		// Valid Callback registrars
		SwitchGetType*				getSwitch		= nullptr;
		SwitchSetType*				setSwitch		= nullptr;
		Features::Id				feature			= Features::Id::Max;
		bool*						bFlag			= nullptr;
		const PakMods::PakMod*		Mod				= nullptr;
		const PakMods::PakSwitch*	ModSwitch		= nullptr;
		ModTab*						SectionTab		= nullptr;
		const wchar_t*				szAbout			= nullptr;
		wchar_t**					szField			= nullptr;
		TextType*					readValue		= nullptr;
		TextType*					whenRead		= nullptr;
		bool						isPrivate		= false;
		StatShowType*				showStat		= nullptr;
		const TTHPlugins::Plugin*	Plugin			= nullptr;
		TTHChoiceGetType*			pluginGet		= nullptr;
		TTHChoiceSetType*			pluginSet		= nullptr;
		TTHTextType*				pluginText		= nullptr;

		bool IsIni() const { return szSection != nullptr; }
		bool IsLive() const { return liveSet != nullptr; }
		bool IsInfo() const { return refresh != nullptr; }
		bool IsAction() const { return action != nullptr; }
		bool IsCategory() const { return !IsIni() && !IsLive() && !IsInfo() && !IsAction(); }
	};

	void Restart(const std::wstring& beforeStart = L"");
	void AddSettingsOption(const ModOption& option);
	const wchar_t* Own(const std::wstring& text);

	std::vector<ModListValue> OffOn()
	{
		std::vector<ModListValue> choices;
		ModListValue choice = {};

		choice.szLabel = L"OFF";
		choice.szIniValue = "false";
		choices.push_back(choice);

		choice = {};
		choice.szLabel = L"ON";
		choice.szIniValue = "true";
		choices.push_back(choice);
		return choices;
	}
	constexpr int32_t OFF = 0;
	constexpr int32_t ON = 1;

	std::vector<ModListValue> AttractDelays()
	{
		std::vector<ModListValue> choices;
		ModListValue choice = {};

		choice.szLabel = L"GAME";
		choice.szIniValue = "Game";
		choice.szDescription = L"After 30 seconds, like the game.";
		choices.push_back(choice);

		choice = {};
		choice.szLabel = L"1 MINUTE";
		choice.szIniValue = "60";
		choices.push_back(choice);

		choice = {};
		choice.szLabel = L"2 MINUTES";
		choice.szIniValue = "120";
		choices.push_back(choice);

		choice = {};
		choice.szLabel = L"5 MINUTES";
		choice.szIniValue = "300";
		choices.push_back(choice);

		choice = {};
		choice.szLabel = L"10 MINUTES";
		choice.szIniValue = "600";
		choices.push_back(choice);

		choice = {};
		choice.szLabel = L"NEVER";
		choice.szIniValue = "Never";
		choice.szDescription = L"Attract mode never starts."; // technically it's 999 seconds
		choices.push_back(choice);
		return choices;
	}

	std::vector<ModListValue> LogLevels()
	{
		std::vector<ModListValue> choices;
		ModListValue choice = {};

		choice.szLabel = L"NONE";
		choice.szIniValue = "0";
		choice.szDescription = L"Results only.";
		choices.push_back(choice);

		choice = {};
		choice.szLabel = L"VERBOSE";
		choice.szIniValue = "2";
		choice.szDescription = L"Adds addresses and each step.";
		choices.push_back(choice);

		choice = {};
		choice.szLabel = L"DEBUG";
		choice.szIniValue = "5";
		choice.szDescription = L"Adds debug checks.";
		choices.push_back(choice);

		choice = {};
		choice.szLabel = L"FLOOD";
		choice.szIniValue = "10";
		choice.szDescription = L"Also logs every call from the FLOOD rows you turned on.";
		choices.push_back(choice);

		choice = {};
		choice.szLabel = L"DROWN";
		choice.szIniValue = "100";
		choice.szDescription = L"Logs everything and ignores the FLOOD rows.";
		choices.push_back(choice);
		return choices;
	}

	static std::vector<ModOption*> SettingsOptions;

	#define MK_MODS_NOTE		L"\n\n" MK_BOLD(L"Changes apply after a restart.") L"\n" MK_RED(L"Turn mods off before playing online.")
	constexpr const wchar_t*	MODS_DESC			= L"Mods in Content\\Mods, loaded over the game's files." MK_MODS_NOTE; // Priority = 4
	constexpr const wchar_t*	PAKS_DESC			= L"Mods in Content\\Paks, loaded by the game in its own order." MK_MODS_NOTE; // Priority = 3
	constexpr const wchar_t*	PLUGINS_DESC		= L"Mods in Win64\\TTHPlugins, loaded after the mod." MK_MODS_NOTE;
	static const wchar_t*		LIVE_DESC			= HookText(L"Toggle %ls features while you play. Applied instantly.\n\n" MK_BOLD(L"Changes apply right away."), HookInfo.szWideName);
	constexpr const wchar_t*	LOGGING_DESC		= L"What the console shows for this session.";
	constexpr const wchar_t*	AUTHOR_URL			= L"http://thethiny.com/social/twitter";
	static const wchar_t*		ABOUT_DESC			= HookText(L"%ls adds mod tools and features to Mortal Kombat 1. Made by %hs.", HookInfo.szWideName, HookInfo.szMaintainer);
	constexpr const wchar_t*	PROFILE_DESC		= L"Read from your profile while you play. Select a row to see its value.";
	constexpr const wchar_t*	TOKENS_DESC			= L"Read from your profile while you play. Select a row to see its value.\n\n" MK_RED(L"DO NOT SHARE THEM WITH ANYONE");
	static const wchar_t*		IN_GAME_DESC		= HookText(L"%ls features you can change during a fight. Changes apply instantly.", HookInfo.szWideName);
	constexpr const wchar_t*	MENU_TITLE_KEY		= L"SettingsSubMenuTitle";
	constexpr int32_t			MOD_OPTION_DEFAULT	= ON;

	struct ModPage {
		const wchar_t*						szTabKey;
		const wchar_t*						szDescription;
		std::vector<ModOption*>				options;
		std::vector<MK12::FSettingsOption*>	gameOptions;
	};

	struct ModTab {
		const wchar_t*			szTabKey;
		const wchar_t*			szDescKey;
		std::vector<ModPage*>	pages;
		size_t					current = 0;

		ModPage* Shown() const { return pages[current]; }
	};
	constexpr const wchar_t* SECTION_TITLE = L"SECTION";

	static std::vector<ModOption*>	ModOptions;
	static std::vector<ModOption*>	MenuOptions;
	static std::vector<ModPage*>	SettingsPages;
	static ModPage ModsFolderPage	= { L"CONTENT\\MODS", MODS_DESC };
	static ModPage PaksPage			= { L"CONTENT\\PAKS", PAKS_DESC };
	static ModPage PluginsPage		= { L"TTH PLUGINS", PLUGINS_DESC };
	static ModPage LivePage			= { L"LIVE FEATURES", LIVE_DESC };
	static ModPage AboutPage		= { L"ABOUT", ABOUT_DESC };
	static ModPage LoggingPage		= { L"LOGGING", LOGGING_DESC };
	static ModPage AccountPage		= { L"ACCOUNT", PROFILE_DESC };
	static ModPage TokensPage		= { L"TOKENS", TOKENS_DESC };
	static ModPage FloydPage		= { L"FLOYD", PROFILE_DESC };
	static ModPage InGamePage		= { HookInfo.szWideName, IN_GAME_DESC };
	static ModPage InGameDebugPage	= { HookInfo.szWideName, IN_GAME_DESC };

	static ModTab SettingsTab		= { HookInfo.szSettingsTab, PAGE_DESC_KEY };
	static ModTab PakModsTab		= { L"PAK MODS", HookText(L"%lsPakModsDesc", HookInfo.szTextKeyPrefix), { &ModsFolderPage, &PaksPage } };
	static ModTab PluginsTab		= { L"TTH PLUGINS", HookText(L"%lsPluginsDesc", HookInfo.szTextKeyPrefix), { &PluginsPage } };
	static ModTab LiveTab			= { L"LIVE FEATURES", HookText(L"%lsLiveDesc", HookInfo.szTextKeyPrefix), { &LivePage } };
	static ModTab LoggingTab		= { L"LOGGING", HookText(L"%lsLoggingDesc", HookInfo.szTextKeyPrefix), { &LoggingPage } };
	static ModTab AboutTab			= { L"ABOUT", HookText(L"%lsAboutDesc", HookInfo.szTextKeyPrefix), { &AboutPage } };
	static ModTab ProfileTab		= { L"PROFILE", HookText(L"%lsProfileDesc", HookInfo.szTextKeyPrefix), { &AccountPage, &TokensPage, &FloydPage } };
	static ModTab InGameTab			= { HookInfo.szWideName, HookText(L"%lsInGameDesc", HookInfo.szTextKeyPrefix), { &InGamePage } };
	static ModTab InGameDebugTab	= { HookInfo.szWideName, HookText(L"%lsInGameDesc", HookInfo.szTextKeyPrefix), { &InGameDebugPage } };

	static std::vector<ModTab*> PluginSettingsTabs;
	static std::vector<ModTab*> PluginMenuTabs;

	void AddPluginTabs(std::vector<ModTab*>& tabs, const std::vector<ModTab*>& pluginTabs)
	{
		for (size_t i = 0; i < pluginTabs.size(); i++)
		{
			if (!pluginTabs[i]->pages.empty())
				tabs.push_back(pluginTabs[i]);
		}
	}

	std::vector<ModTab*> SettingsTabs()
	{
		std::vector<ModTab*> tabs;
		tabs.push_back(&SettingsTab);
		AddPluginTabs(tabs, PluginSettingsTabs);
		return tabs;
	}

	std::vector<ModTab*> MenuTabs()
	{
		std::vector<ModTab*> tabs;
		tabs.push_back(&PakModsTab);
		tabs.push_back(&PluginsTab);
		tabs.push_back(&LiveTab);
		tabs.push_back(&ProfileTab);
		tabs.push_back(&LoggingTab);
		tabs.push_back(&AboutTab);
		AddPluginTabs(tabs, PluginMenuTabs);
		return tabs;
	}

	std::vector<ModTab*> AllTabs()
	{
		std::vector<ModTab*> tabs;
		tabs.push_back(&SettingsTab);
		tabs.push_back(&PakModsTab);
		tabs.push_back(&PluginsTab);
		tabs.push_back(&LiveTab);
		tabs.push_back(&ProfileTab);
		tabs.push_back(&LoggingTab);
		tabs.push_back(&AboutTab);
		tabs.push_back(&InGameTab);
		tabs.push_back(&InGameDebugTab);
		AddPluginTabs(tabs, PluginSettingsTabs);
		AddPluginTabs(tabs, PluginMenuTabs);
		return tabs;
	}

	static std::vector<ModTab*> SplitTabs;
	bool HasSections();

	std::vector<ModTab*> Entries(const std::vector<ModTab*>& tabs)
	{
		if (HasSections())
			return tabs;

		std::vector<ModTab*> out;

		for (size_t i = 0; i < tabs.size(); i++)
		{
			ModTab* tab = tabs[i];
			if (tab->pages.size() == 1)
			{
				out.push_back(tab);
				continue;
			}

			for (size_t j = 0; j < tab->pages.size(); j++)
			{
				ModPage* tabPage = tab->pages[j];

				ModTab* same = nullptr;

				for (size_t k = 0; k < SplitTabs.size() && !same; k++)
				{
					if (SplitTabs[k]->pages.front() == tabPage)
						same = SplitTabs[k];
				}

				if (!same)
				{
					same = new ModTab;
					same->szTabKey = Own(std::wstring(tab->szTabKey) + L": " + tabPage->szTabKey);
					same->szDescKey = Own(std::wstring(tab->szDescKey) + L"_" + tabPage->szTabKey);
					same->pages.push_back(tabPage);
					SplitTabs.push_back(same);
				}

				out.push_back(same);
			}
		}

		return out;
	}

	std::vector<ModPage*> AllPages()
	{
		std::vector<ModPage*> pages;

		std::vector<ModTab*> tabs = AllTabs();

		for (size_t i = 0; i < tabs.size(); i++)
			pages.insert(pages.end(), tabs[i]->pages.begin(), tabs[i]->pages.end());

		return pages;
	}
	static std::vector<ModOption*> AllOptions;
	static std::vector<ModTab*> AddedTabs;
	static std::vector<ModTab*> ShownTabs;

	struct GameOptionCopy {
		char*									lpMemory;
		std::vector<MK12::FSettingsListValue>	values;
	};
	static std::vector<GameOptionCopy*> GameOptions;
	static bool bInitialized = false;
	static bool menuBuilt = false;
	static bool menuBuildFailed = false;
	static bool ownMenuOpen = false;

	static ULONGLONG lastChangeTick = 0;
	static int openScreens = 0;
	static MK12::USettingsScreen* activeScreen = nullptr;
	static int32_t firstOwnPage = 0;
	static bool askNow = false;
	static std::vector<int32_t> LastAskedValues;

	int32_t ReadValue(const ModOption& option)
	{
		CIniReader Ini((char*)option.szIniFile);
		char* stored = Ini.ReadString((char*)option.szSection, (char*)option.szKey, "");

		int32_t value = option.defaultValue;

		for (int32_t i = 0; i < (int32_t)option.choices.size(); i++)
		{
			if (!_stricmp(stored, option.choices[i].szIniValue))
			{
				value = i;
				break;
			}
		}

		delete[] stored;
		return value;
	}

	void WriteValue(const ModOption& option)
	{
		CIniReader Ini((char*)option.szIniFile);
		Ini.WriteString((char*)option.szSection, (char*)option.szKey, (char*)option.choices[option.value].szIniValue);
	}

	const wchar_t* Own(const std::wstring& text)
	{
		wchar_t* copy = new wchar_t[text.size() + 1];
		wcscpy_s(copy, text.size() + 1, text.c_str());
		return copy;
	}

	std::wstring Upper(std::wstring text)
	{
		for (size_t i = 0; i < text.size(); i++)
			text[i] = (wchar_t)towupper(text[i]);

		return text;
	}

	std::wstring Red(const std::wstring& text)
	{
		return L"<FONT COLOR='" MK_RED_COLOR L"'>" + text + L"</font>";
	}
	std::wstring Green(const std::wstring& text)
	{
		return L"<FONT COLOR='" MK_GREEN_COLOR L"'>" + text + L"</font>";
	}

	std::wstring Widen(const std::string& text)
	{
		return std::wstring(text.begin(), text.end());
	}

	std::wstring OverrideList(const std::vector<PakMods::PakOverride>& mods)
	{
		/*std::wstring text;

		for (size_t i = 0; i < mods.size(); i++)
		{
			if (!text.empty())
				text += L", ";

			text += Widen(mods[i].szKey) + L" (" + std::to_wstring(mods[i].files) + L")";
		}

		return text;*/
		std::vector<std::wstring> names;

		for (size_t i = 0; i < mods.size(); i++)
			names.push_back(Widen(mods[i].szKey) + L" (" + std::to_wstring(mods[i].files) + L")");

		return JoinNames(names);
	}

	std::wstring LoadText(const PakMods::PakMod& pakMod)
	{
		const PakMods::PakLoadInfo* load = &pakMod.load;

		std::wstring text;

		std::wstring ifOn;
		if (!pakMod.bEnabled)
			ifOn = L"If you turn it on: ";

		if (!load->contentsRead)
			text += L"\n\nCouldn't read its file list, it may be encrypted.";

		if (!load->lostTo.empty())
		{
			std::wstring lost = L"Partly overridden. ";
			if (load->lost >= load->files)
				lost = L"Won't load, another mod overrides it. ";

			text += L"\n\n" + Red(ifOn + lost)
				+ std::to_wstring(load->lost) + L" of its " + std::to_wstring(load->files) + L" files come from " + OverrideList(load->lostTo)
				+ L", which load over it.";
		}

		if (!load->winsOver.empty())
			text += L"\n\n" + (MK_BOLD(L"Overrides: ") + OverrideList(load->winsOver));

		if (load->assetsInPakOnly) // Useful for replacer mods
			text += L"\n\n" + Red(ifOn + L"Probably won't load.") + L" Its assets are only in a .pak, but this game loads them from .utoc and .ucas files.";

		if (load->afterGameFiles) // Useful only for fallback mods
			text += L"\n\n" + Red(ifOn + L"Loads after some of the game's own files,") + L" so the game's files win where they overlap. "
																						 L"Move it into a folder that sorts after "
				+ load->szLastGamePak + L", like pakchunk99-mods.";

		return text;
	}

	std::wstring LoadSummary(const PakMods::PakMod& pakMod)
	{
		const PakMods::PakLoadInfo& load = pakMod.load;
		if (!load.lostTo.empty() && load.lost >= load.files)
			return L"Won't load: " + Widen(load.lostTo.front().szKey) + L" overrides it.";

		if (!load.lostTo.empty())
			return L"Partly overridden by " + Widen(load.lostTo.front().szKey) + L".";

		if (load.assetsInPakOnly)
			return L"Probably won't load: assets in a .pak only.";

		if (load.afterGameFiles)
			return L"Loads after some of the game's own files.";

		return L"";
	}

	std::wstring EngineValues(const EngineConfig::LooseFile& file)
	{
		std::wstring text;

		for (size_t i = 0; i < file.values.size(); i++)
		{
			if (!text.empty())
				text += L", ";

			text += file.values[i].szKey + L"=" + file.values[i].szText;
		}

		if (text.empty())
			return L"none";

		return text;
	}

	/*std::wstring GetModPath(PakMods::Source from, const std::wstring& folder)
	{
		std::wstring path = L"Content\\Paks";
		if (from == PakMods::Source::ModsFolder)
			path = L"Content\\Mods";

		if (folder.empty())
			return path;

		return path + L"\\" + folder;
	}*/
	std::wstring GetModPath(const PakMods::PakMod& pakMod, const std::wstring& folder)
	{
		if (folder.empty())
			return pakMod.szRootName;

		return pakMod.szRootName + L"\\" + folder;
	}

	std::wstring GetLoadOrderText(const PakMods::PakMod& pakMod)
	{
		std::wstring text = L"\n\n" MK_BOLD(L"Load order: ");

		if (pakMod.from == PakMods::Source::Paks)
			return text + L"the game's own order, by path. Content\\Mods loads over it.";

		if (pakMod.priority >= 0)
		{
			std::wstring priority = std::to_wstring(pakMod.priority);
			return text + L"priority " + priority + L" from its name (_P" + priority + L"), over the mods without one. Higher wins.";
		}

		return text + L"over the game's files, like every mod in Content\\Mods. When two mods change the same file, the one whose name comes last wins. "
					  L"End its name with _P and a number to raise it."; // TODO: Probably needs more rewording cuz it depends if ucas/utoc exist or not.
	}

	const wchar_t* GetKindText(PakMods::Kind type)
	{
		if (type == PakMods::Kind::Pak)
			return L".pak only";

		if (type == PakMods::Kind::IoStore)
			return L".pak, .utoc and .ucas";

		return HookText(L".utoc and .ucas, loaded by %ls (the game only looks for .pak files)", HookInfo.szWideName);
	}

	std::wstring PakFiles(const PakMods::PakMod& pakMod)
	{
		if (pakMod.paks.size() == 1)
			return GetKindText(pakMod.paks.front().type);

		std::wstring text = std::to_wstring(pakMod.paks.size()) + L" paks";

		for (size_t i = 0; i < pakMod.paks.size(); i++)
		{
			const PakMods::PakContainer& pak = pakMod.paks[i];
			std::wstring name = pak.szName;
			if (!pak.szFolder.empty())
				name = pak.szFolder + L"/" + pak.szName;

			text += L"\n" + name + L": " + GetKindText(pak.type);
		}

		return text;
	}

	std::wstring BackSlashes(std::wstring path)
	{
		for (size_t i = 0; i < path.size(); i++)
		{
			if (path[i] == L'/')
				path[i] = L'\\';
		}

		return path;
	}

	std::wstring PlainText(const std::wstring& text)
	{
		std::wstring out;

		for (size_t i = 0; i < text.size(); i++)
		{
			wchar_t character = text[i];
			if (character == L'<')
				out += L"&lt;";
			else if (character == L'>')
				out += L"&gt;";
			else if (character == L'&')
				out += L"&amp;";
			else
				out += character;
		}

		return out;
	}

	std::wstring DescriptionText(const std::wstring& description)
	{
		if (description.empty())
			return L"";

		return L"\n\n" + PlainText(description);
	}

	bool IsModTitleTaken(const std::wstring& title)
	{
		for (size_t i = 0; i < ModOptions.size(); i++)
		{
			if (title == ModOptions[i]->szTitle)
				return true;
		}

		return false;
	}

	std::wstring UniqueModTitle(std::wstring title, const std::wstring& where)
	{
		if (IsModTitleTaken(title))
			title += L" (" + Upper(where) + L")";

		for (int i = 2; IsModTitleTaken(title); i++)
			title += L" " + std::to_wstring(i);

		return title;
	}

	ModOption* AddModOption(ModPage& tabPage, const ModOption& option, const std::wstring& summary = L"")
	{
		ModOption* added = new ModOption(option);
		added->szIniFile = StateFile::FileName();

		if (!summary.empty())
			added->choices[ON].szDescription = Own(summary);

		ModOptions.push_back(added);
		tabPage.options.push_back(added);
		return added;
	}

	std::wstring InsideText(const PakMods::PakMod& pakMod, const PakMods::PakSwitch& entry)
	{
		if (entry.isFolder)
		{
			std::wstring paks;

			for (size_t i = 0; i < pakMod.switches.size(); i++)
			{
				const PakMods::PakSwitch& pak = pakMod.switches[i];
				if (!pak.isFolder && pak.szPath.size() > entry.szPath.size() && !_wcsnicmp(pak.szPath.c_str(), (entry.szPath + L"/").c_str(), entry.szPath.size() + 1))
					paks += L"\n" + BackSlashes(pak.szPath.substr(entry.szPath.size() + 1));
			}

			return L"Folder " + GetModPath(pakMod, BackSlashes(pakMod.szFolder + L"/" + entry.szPath)) + L"." + DescriptionText(entry.szDescription)
				+ L"\n\n" MK_BOLD(L"Paks: ") + paks + L"\n\nTurning it off stops all its paks from loading. Requires a restart.";
		}

		const PakMods::PakContainer& pak = pakMod.paks[entry.pak];
		std::wstring off;
		if (!pak.loads && entry.bEnabled)
			off = L"\n\n" + Red(L"Doesn't load: a folder above it or its mod is off.");

		std::wstring folder = pakMod.szFolder;
		if (!pak.szFolder.empty())
			folder += L"/" + pak.szFolder;

		return L"In " + GetModPath(pakMod, BackSlashes(folder)) + L"."
			+ DescriptionText(pak.szDescription) + L"\n\n" MK_BOLD(L"Files: ") + GetKindText(pak.type) + off
			+ L"\n\nLoads only when the folders above it and its mod are on too. Turning it off stops it from loading. Requires a restart.";
	}

	void DescribeInside(ModOption& option)
	{
		option.szInfoText = InsideText(*option.Mod, *option.ModSwitch);
		option.szDescription = option.szInfoText.c_str();
	}

	void AddInsideOptions(ModPage& tabPage, const PakMods::PakMod& pakMod)
	{
		for (size_t i = 0; i < pakMod.switches.size(); i++)
		{
			const PakMods::PakSwitch& entry = pakMod.switches[i];

			std::wstring indent;

			for (int j = 0; j < entry.depth; j++)
				indent += L"- ";

			ModOption insideOption = {};
			insideOption.szTitle = Own(UniqueModTitle(indent + Upper(entry.szName), BackSlashes(pakMod.szName + L"/" + entry.szPath)));
			insideOption.szSection = StateFile::MODS;
			insideOption.szKey = entry.szKey.c_str();
			insideOption.choices = OffOn();
			insideOption.defaultValue = MOD_OPTION_DEFAULT;
			insideOption.Mod = &pakMod;
			insideOption.ModSwitch = &entry;
			insideOption.describe = DescribeInside;
			AddModOption(tabPage, insideOption);
		}
	}

	std::wstring ModText(const PakMods::PakMod& pakMod)
	{
		std::wstring engine;

		std::vector<const EngineConfig::LooseFile*> files = EngineConfig::FilesFor(pakMod);

		for (size_t i = 0; i < files.size(); i++)
			engine += EngineValues(*files[i]);

		if (!engine.empty())
			engine = L"\n\n" MK_BOLD(L"Engine settings: ") + engine;

		std::wstring description = pakMod.szDescription;
		if (pakMod.paks.size() == 1 && !pakMod.paks.front().szDescription.empty())
			description = pakMod.paks.front().szDescription;

		std::wstring inside;
		if (!pakMod.switches.empty())
			inside = L"\n\nEach pak, and each folder with several paks, has its own switch below.";

		return L"In " + GetModPath(pakMod, BackSlashes(pakMod.szFolder)) + L"." + DescriptionText(description) + L"\n\n" MK_BOLD(L"Files: ") + PakFiles(pakMod)
			+ engine + GetLoadOrderText(pakMod) + LoadText(pakMod) + inside + L"\n\nTurning it off stops it from loading after a restart.";
	}

	void DescribeMod(ModOption& option)
	{
		option.szInfoText = ModText(*option.Mod);
		option.szDescription = option.szInfoText.c_str();
	}

	void RefreshEmpty(ModOption& option)
	{
		wcsncpy_s(option.szInfoLabel, L"EMPTY", _TRUNCATE);
	}

	void AddNoModsOption(ModPage& tabPage, const wchar_t* description)
	{
		ModOption* noModsOption = new ModOption;
		noModsOption->szTitle = L"NO MODS YET";
		noModsOption->szDescription = description;
		noModsOption->needsRestart = false;
		noModsOption->refresh = RefreshEmpty;

		ModListValue choice = {};
		choice.szLabel = noModsOption->szInfoLabel;
		noModsOption->choices.push_back(choice);
		ModOptions.push_back(noModsOption);
		tabPage.options.push_back(noModsOption);
	}

	void AddActionOption(ModPage& tabPage, const wchar_t* title, const wchar_t* description, ActionType* action)
	{
		ModOption* actionOption = new ModOption;
		actionOption->szTitle = title;
		actionOption->szDescription = description;
		actionOption->needsRestart = false;
		actionOption->action = action;
		ModOptions.push_back(actionOption);
		tabPage.options.push_back(actionOption);
	}

	std::wstring PowerShellQuoted(const std::wstring& text)
	{
		std::wstring out = L"'";

		for (size_t i = 0; i < text.size(); i++)
		{
			if (text[i] == L'\'')
				out += L"''";
			else
				out += text[i];
		}

		return out + L"'";
	}

	std::wstring MovePaksModsScript(size_t& moved)
	{
		static const wchar_t* extensions[] = { L".pak", L".utoc", L".ucas", L".sig" };

		std::wstring script;
		moved = 0;

		const std::vector<PakMods::PakMod>& mods = PakMods::List();

		for (size_t i = 0; i < mods.size(); i++)
		{
			const PakMods::PakMod& pakMod = mods[i];
			if (pakMod.from != PakMods::Source::Paks)
				continue;

			std::wstring to = PakMods::PathAppend(PakMods::Root(PakMods::Source::ModsFolder), pakMod.szFolder);

			bool hasAny = false;

			for (size_t j = 0; j < _countof(extensions); j++)
			{
				std::wstring from = PakMods::PathAppend(PakMods::PathAppend(PakMods::Root(PakMods::Source::Paks), pakMod.szFolder), pakMod.szName + extensions[j]);
				if (GetFileAttributesW(from.c_str()) == INVALID_FILE_ATTRIBUTES)
					continue;

				hasAny = true;
				script += L"New-Item -ItemType Directory -Force -Path " + PowerShellQuoted(to) + L" | Out-Null\r\n";
				script += L"Move-Item -LiteralPath " + PowerShellQuoted(from) + L" -Destination " + PowerShellQuoted(to) + L" -ErrorAction SilentlyContinue\r\n";
			}

			moved += hasAny;
		}

		return script;
	}

	void RestartIfYes(bool answeredYes)
	{
		if (answeredYes)
			Restart();
	}

	void AskRestart()
	{
		GameMessageBox::Ask(L"Restart the game now?", RestartIfYes, HookInfo.szWideName);
	}

	void MoveModsIfYes(bool answeredYes)
	{
		size_t moved = 0;

		if (answeredYes)
			Restart(MovePaksModsScript(moved));
	}

	void AskMoveMods()
	{
		size_t count = 0;
		MovePaksModsScript(count);
		if (!count)
		{
			GameMessageBox::Confirm(L"Content\\Paks has no mods to move.", nullptr, HookInfo.szWideName);
			return;
		}

		GameMessageBox::Ask(L"Move " + std::to_wstring(count) + L" mods from Content\\Paks to Content\\Mods and restart the game?", MoveModsIfYes, HookInfo.szWideName);
	}

	void AddModsActions()
	{
		AddActionOption(ModsFolderPage, L"RESTART NOW", L"Restarts the game to apply your mod changes.", AskRestart); // TODO: Remove the powershell and replace with UE
		AddActionOption(ModsFolderPage, L"MOVE MODS TO MODS FOLDER", L"Moves your mods from Content\\Paks to Content\\Mods, then restarts the game. "
																	 L"There MK12TTH orders them and shows what each one overrides.\n\nA pak right in Content\\Paks becomes a mod of its own, "
																	 L"a folder of paks becomes one mod with a switch for each pak.", // TODO: Too long, make it shorter and call it Reorganize mods
			AskMoveMods);
	}

	void AddModCategory(ModPage& tabPage, const wchar_t* title)
	{
		ModOption* categoryOption = new ModOption;
		categoryOption->szTitle = title;
		ModOptions.push_back(categoryOption);
		tabPage.options.push_back(categoryOption);
	}

	bool HasModsIn(PakMods::Source from)
	{
		const std::vector<PakMods::PakMod>& mods = PakMods::List();

		for (size_t i = 0; i < mods.size(); i++)
		{
			if (mods[i].from == from)
				return true;
		}

		return false;
	}

	void AddModOptions()
	{
		const std::vector<PakMods::PakMod>& mods = PakMods::List();
		AddModsActions();
		AddModCategory(ModsFolderPage, L"MODS");
		AddModCategory(PaksPage, L"PAKS");

		// if (!HasModsIn(PakMods::Source::ModsFolder))
		if (!HasModsIn(PakMods::Source::ModsFolder) && !HasModsIn(PakMods::Source::ExtraFolder))
			AddNoModsOption(ModsFolderPage, HookText(L"Put mods in Content\\Mods: each folder is one mod, with its .pak, .utoc and .ucas files and its Engine.ini. "
													 L"A pak right in Content\\Mods is a mod of its own.\n\nMods there load over the game's files and over Content\\Paks, "
													 L"%ls orders them, and each can be turned off here.",
												HookInfo.szWideName)); // TODO: Reorganize like the one above it

		if (!HasModsIn(PakMods::Source::Paks))
			AddNoModsOption(PaksPage, HookText(L"No mods in Content\\Paks. Mods go in Content\\Mods. Requires %ls to be active.", HookInfo.szWideName));

		for (size_t i = 0; i < mods.size(); i++)
		{
			const PakMods::PakMod& pakMod = mods[i];

			// Plugins' folders show with Content\\Mods: they load and switch the same way
			ModPage* modPage = &PaksPage;
			std::wstring place = L"Paks";
			// if (pakMod.from == PakMods::Source::ModsFolder)
			if (pakMod.from != PakMods::Source::Paks)
			{
				modPage = &ModsFolderPage;
				place = L"Mods";
			}

			if (!pakMod.szFolder.empty())
				place = pakMod.szFolder;

			ModOption modOption = {};
			modOption.szTitle = Own(UniqueModTitle(Upper(pakMod.szName), place));
			modOption.szSection = StateFile::MODS;
			modOption.szKey = pakMod.szKey.c_str();
			modOption.choices = OffOn();
			modOption.defaultValue = MOD_OPTION_DEFAULT;
			modOption.Mod = &pakMod;
			modOption.describe = DescribeMod;
			AddModOption(*modPage, modOption, LoadSummary(pakMod));
			AddInsideOptions(*modPage, pakMod);
		}
	}

	ModOption* AddMenuOption(ModPage& tabPage, const ModOption& option)
	{
		ModOption* added = new ModOption(option);
		MenuOptions.push_back(added);
		tabPage.options.push_back(added);
		return added;
	}

	void AddCategory(ModPage& tabPage, const wchar_t* title)
	{
		ModOption categoryOption = {};
		categoryOption.szTitle = title;
		AddMenuOption(tabPage, categoryOption);
	}

	int32_t SwitchGet(ModOption& option)
	{
		if (option.getSwitch(option))
			return ON;

		return OFF;
	}
	void SwitchSet(ModOption& option, int32_t value)
	{
		option.setSwitch(option, value == ON);
	}
	int32_t UnavailableGet(ModOption& option)
	{
		return 0;
	}
	void UnavailableSet(ModOption& Option, int32_t Value) {}

	ModOption* AddLiveOption(ModPage& tabPage, const wchar_t* title, const wchar_t* description, SwitchGetType* get, SwitchSetType* set,
		bool isAvailable = true, const wchar_t* needs = nullptr)
	{
		ModOption liveOption = {};
		liveOption.szTitle = title;
		liveOption.szDescription = description;
		liveOption.choices = OffOn();
		liveOption.needsRestart = false;

		if (!isAvailable)
		{
			liveOption.choices.clear();
			ModListValue choice = {};
			choice.szLabel = L"UNAVAILABLE";
			liveOption.choices.push_back(choice);

			if (needs)
				liveOption.szDescription = Own(std::wstring(description) + L"\n\n" MK_RED(L"Needs ") + needs + HookText(MK_RED(L" in Settings > %ls, then a restart."), HookInfo.szSettingsTab));

			liveOption.liveGet = UnavailableGet;
			liveOption.liveSet = &UnavailableSet;
			return AddMenuOption(tabPage, liveOption);
		}

		liveOption.getSwitch = get;
		liveOption.setSwitch = set;
		liveOption.liveGet = SwitchGet;
		liveOption.liveSet = SwitchSet;
		return AddMenuOption(tabPage, liveOption);
	}

	std::wstring NeedsText(Features::Id which)
	{
		/*std::wstring text;

		const std::vector<Features::Id>& needs = Features::Get(which)->needs;

		for (size_t i = 0; i < needs.size(); i++)
		{
			if (text.empty())
				text = L"\n\n" MK_BOLD(L"Needs: ");
			else
				text += L", ";

			std::wstring title = Features::Get(needs[i])->szTitle;

			if (Features::IsHooked(needs[i]))
				text += Green(title);
			else
				text += Red(title);
		}

		return text;*/
		std::vector<std::wstring> titles;

		const std::vector<Features::Id>& needs = Features::Get(which)->needs;

		for (size_t i = 0; i < needs.size(); i++)
		{
			std::wstring title = Features::Get(needs[i])->szTitle;

			if (Features::IsHooked(needs[i]))
				titles.push_back(Green(title));
			else
				titles.push_back(Red(title));
		}

		if (titles.empty())
			return L"";

		return L"\n\n" MK_BOLD(L"Needs: ") + JoinNames(titles);
	}

	bool FeatureGet(ModOption& option)
	{
		return Features::IsActive(option.feature);
	}
	void FeatureSet(ModOption& option, bool isOn)
	{
		Features::SetActive(option.feature, isOn);
	}

	ModOption* AddFeatureOption(ModPage& tabPage, Features::Id which)
	{
		const Features::FeatureDefinition* feature = Features::Get(which);

		bool isHooked = Features::IsHooked(which);
		const wchar_t* description = feature->szDescription;
		if (!isHooked)
			description = Own(std::wstring(feature->szDescription) + NeedsText(which) + L"\n\n" MK_RED(L"Not available: ") + Features::Explain(which));

		ModOption* featureOption = AddLiveOption(tabPage, feature->szTitle, description, FeatureGet, FeatureSet, isHooked);
		featureOption->feature = which;
		return featureOption;
	}

	void AddFeatureSetting(Features::Id which)
	{
		if (!Features::HasStartupSwitch(which))
			return;

		const Features::FeatureDefinition* feature = Features::Get(which);
		std::wstring text = feature->szDescription;
		if (feature->type == Features::Kind::Live)
			text += L"\n\nToggle it while playing in MODS > LIVE FEATURES.";

		text += NeedsText(which);

		std::wstring why = Features::Explain(which);
		if (!why.empty() && Features::GetState(which) != Features::State::Disabled)
			text += L"\n\n" MK_RED(L"Not running: ") + why;

		std::vector<ModListValue> choices = OffOn();

		if (!feature->modes.empty())
		{
			choices.clear();

			for (size_t i = 0; i < feature->modes.size(); i++)
			{
				ModListValue choice = {};
				choice.szLabel = feature->modes[i].szLabel;
				choice.szIniValue = feature->modes[i].szIniValue;
				choices.push_back(choice);
			}
		}

		int32_t defaultValue = OFF;
		if (feature->bIniDefault)
			defaultValue = ON;

		ModOption settingOption = {};
		settingOption.szTitle = feature->szTitle;
		settingOption.szDescription = Own(text);
		settingOption.szSection = feature->szIniSection;
		settingOption.szKey = feature->szIniKey;
		settingOption.choices = choices;
		settingOption.defaultValue = defaultValue;
		AddSettingsOption(settingOption);
	}

	void AddSettingsCategory(const wchar_t* title)
	{
		ModOption* categoryOption = new ModOption;
		categoryOption->szTitle = title;
		SettingsOptions.push_back(categoryOption);
		SettingsPages.back()->options.push_back(categoryOption);
	}

	void AddSettingsPage(const wchar_t* title)
	{
		ModPage* settingsPage = new ModPage;
		settingsPage->szTabKey = title;
		settingsPage->szDescription = PAGE_DESC;
		SettingsPages.push_back(settingsPage);
		SettingsTab.pages.push_back(settingsPage);
	}

	void AddSettingsOption(const ModOption& option)
	{
		ModOption* added = new ModOption(option);
		SettingsOptions.push_back(added);
		SettingsPages.back()->options.push_back(added);
	}

	void AddSettingsOption(const wchar_t* title, const wchar_t* description, const char* section, const char* key, const std::vector<ModListValue>& choices, int32_t defaultValue)
	{
		ModOption settingOption = {};
		settingOption.szTitle = title;
		settingOption.szDescription = description;
		settingOption.szSection = section;
		settingOption.szKey = key;
		settingOption.choices = choices;
		settingOption.defaultValue = defaultValue;
		AddSettingsOption(settingOption);
	}

	void AddSettingsOptions()
	{
		AddSettingsPage(L"GENERAL");
		AddFeatureSetting(Features::Id::ModLoader);
		AddFeatureSetting(Features::Id::PakMods);
		AddFeatureSetting(Features::Id::EngineConfig);
		AddFeatureSetting(Features::Id::FastBoot);
		AddFeatureSetting(Features::Id::KeepRunning);
		AddFeatureSetting(Features::Id::AttractMode);
		AddSettingsCategory(L"NAMES AND AUDIO");
		AddFeatureSetting(Features::Id::NameTable);
		AddFeatureSetting(Features::Id::StringSwap);
		AddFeatureSetting(Features::Id::Announcer);

		AddSettingsPage(L"FLOYD");
		AddFeatureSetting(AppFeature::FloydTracking);
		std::vector<ModListValue> towerModes;
		ModListValue choice = {};

		choice.szLabel = L"GAME";
		choice.szIniValue = "Game";
		choice.szDescription = L"The game's own schedule, read when you open Living Towers. Shows once the Floyd Tower is unlocked.";
		towerModes.push_back(choice);

		choice = {};
		choice.szLabel = L"CALCULATED";
		choice.szIniValue = "Calculated";
		choice.szDescription = L"Worked out from your profile, the same way the game does.";
		towerModes.push_back(choice);
		AddSettingsOption(L"FLOYD TOWER TIMES", L"Where the Floyd Tower times come from.", "Patches", "szFloydTowerMode", towerModes, 0);
		AddFeatureSetting(AppFeature::FloydTowerAlert);
		AddFeatureSetting(AppFeature::FloydFight);
		AddFeatureSetting(AppFeature::FightMetadata);

		AddSettingsPage(L"ONLINE");
		AddFeatureSetting(Features::Id::ProfileGetter);
		AddFeatureSetting(Features::Id::Curl);
		AddFeatureSetting(Features::Id::PrivateServer);

		AddSettingsPage(L"DEBUG");
		AddSettingsOption(L"CONSOLE WINDOW", L"Opens a console window with the mod's logs.",
			"Settings.Debug", "bEnableConsoleWindow", OffOn(), OFF);
		AddSettingsOption(L"LOG LEVEL", L"How much the console shows when the game starts. Change it while playing in MODS > LOGGING.",
			"Settings", "iLogLevel", LogLevels(), 0);
		AddSettingsOption(L"DEBUG LOGS", L"Shows DEBUG logs depending on the LOG LEVEL.",
			"Settings.Debug", "bDebug", OffOn(), OFF);
		AddSettingsOption(L"PAUSE ON START", L"Pauses the game at startup until you press OK, so a debugger can attach.",
			"Settings.Debug", "bPauseOnStart", OffOn(), OFF);
		AddSettingsOption(L"FLOYD DEBUG", L"Shows Floyd dev logs: hash inputs, seeds, and extracted IDs." MK_NEEDS(L"FLOYD TRACKING"),
			"Settings.Debug", "bFloydDebug", OffOn(), OFF);
		AddSettingsOption(L"PROFILE DEBUG", L"Shows profile dev logs: platform, platform ID, and save key." MK_NEEDS(L"PROFILE GETTER"),
			"Settings.Debug", "bProfileDebug", OffOn(), OFF);
		AddSettingsOption(L"DEV LOGS", L"Shows the developers' investigation logs and checks. Some of them only start with the game.",
			"Settings.Debug", "bDevLogs", OffOn(), OFF);
		AddSettingsOption(L"FNAME FLOOD", L"At LOG LEVEL FLOOD, logs every name lookup.",
			"Settings.Debug.FloodToggles", "bFName", OffOn(), OFF);
		AddSettingsOption(L"CURL FLOOD", L"At LOG LEVEL FLOOD, logs every web request.",
			"Settings.Debug.FloodToggles", "bCurl", OffOn(), OFF);
	}

	bool FlagGet(ModOption& option)
	{
		return *option.bFlag;
	}
	void FlagSet(ModOption& option, bool isOn)
	{
		*option.bFlag = isOn;
	}

	ModOption* AddFlagOption(ModPage& tabPage, const wchar_t* title, const wchar_t* description, bool& flag, bool isAvailable = true, const wchar_t* needs = nullptr)
	{
		ModOption* flagOption = AddLiveOption(tabPage, title, description, FlagGet, FlagSet, isAvailable, needs);
		flagOption->bFlag = &flag;
		return flagOption;
	}

	void SetInfo(ModOption& option, const std::wstring& label, const std::wstring& text)
	{
		wcsncpy_s(option.szInfoLabel, label.c_str(), _TRUNCATE);
		option.szInfoText = text;
		option.szDescription = option.szInfoText.c_str();
	}

	ModOption* AddInfoOption(ModPage& tabPage, const wchar_t* title, OptionType* refresh)
	{
		ModOption info = {};
		info.szTitle = title;
		ModOption* infoOption = AddMenuOption(tabPage, info);
		infoOption->needsRestart = false;
		infoOption->refresh = refresh;

		ModListValue choice = {};
		choice.szLabel = infoOption->szInfoLabel;
		infoOption->choices.push_back(choice);
		return infoOption;
	}

	std::wstring Widen(const char* text)
	{
		if (!text)
			return L"";

		return std::wstring(text, text + strlen(text));
	}

	std::wstring Short(const std::wstring& text, size_t max)
	{
		if (text.size() > max)
			return text.substr(0, max - 3) + L"...";

		return text;
	}

	constexpr const wchar_t* NOT_READ = L"NOT READ YET";

	std::wstring FieldValue(ModOption& option)
	{
		if (!*option.szField)
			return L"";

		return *option.szField;
	}

	std::wstring ReadAsYouPlay()
	{
		return L"Not read yet, the game reads it as you play.";
	}

	void RefreshValueOption(ModOption& option)
	{
		std::wstring value = FieldValue(option);

		std::wstring text = option.szAbout;

		if (!value.empty())
		{
			std::wstring label = Short(value, 20);
			if (option.isPrivate)
				label = L"SELECT TO SEE";

			SetInfo(option, label, text + L"\n\n" MK_BOLD(L"Value: ") + Short(value, 160));
			return;
		}

		if (!Features::IsHooked(option.feature))
			text += L"\n\n" MK_RED(L"Not available: ") + Features::Explain(option.feature);
		else if (!Features::IsActive(option.feature))
			text += L"\n\n" MK_RED(L"Turned off in LIVE FEATURES.");
		else
			text += L"\n\n" + option.whenRead();

		SetInfo(option, NOT_READ, text);
	}

	void AddValueOption(ModPage& tabPage, const wchar_t* title, const wchar_t* about, wchar_t** field, Features::Id source,
		bool isPrivate = false, TextType* whenRead = ReadAsYouPlay)
	{
		ModOption* valueOption = AddInfoOption(tabPage, title, RefreshValueOption);
		valueOption->szAbout = about;
		valueOption->szField = field;
		valueOption->feature = source;
		valueOption->isPrivate = isPrivate;
		valueOption->whenRead = whenRead;
		valueOption->copyValue = FieldValue;
	}

	std::wstring ChallengeList(const std::vector<uint8_t>& challenges, const FloydTowerAlert::FloydStats& stats)
	{
		std::vector<uint8_t> sorted = challenges;
		std::sort(sorted.begin(), sorted.end());

		std::wstring text;

		for (size_t i = 0; i < sorted.size(); i++)
		{
			uint8_t challenge = sorted[i];
			std::wstring line = std::to_wstring(challenge) + L". " + Widen(MK12::EnumMaps::Find(MK12::EnumMaps::FloydChallengeMap, (int)challenge));

			if (stats.isRead && FloydTowerAlert::IsChallengeDone(stats, challenge))
				line = Green(line + L", done");
			else if (stats.isRead)
				line = Red(line);

			if (!text.empty())
				text += L"\n";

			text += line;
		}

		return text;
	}

	std::vector<uint8_t> KnownChallenges(const FloydTowerAlert::FloydStats& stats)
	{
		const HookMetadata::FloydCluesInfo& floyd = HookMetadata::CurrentFloydInfo;
		if (Features::IsActive(AppFeature::FloydTracking) && floyd.hasClues)
			return floyd.Clues;

		std::vector<uint8_t> done;

		for (uint8_t challenge = 1; stats.isRead && challenge <= FloydTower::CHALLENGE_COUNT; challenge++)
		{
			if (FloydTowerAlert::IsChallengeDone(stats, challenge))
				done.push_back(challenge);
		}

		return done;
	}

	int DoneCount(const std::vector<uint8_t>& challenges, const FloydTowerAlert::FloydStats& stats)
	{
		int count = 0;

		for (size_t i = 0; i < challenges.size(); i++)
		{
			if (FloydTowerAlert::IsChallengeDone(stats, challenges[i]))
				count++;
		}

		return count;
	}

	std::wstring FloydTowerText(std::wstring& label)
	{
		time_t now = time(nullptr);

		FloydTower::TowerWindow window;
		FloydTower::Status status = FloydTower::Find(now, HookMetadata::CurrentTacoInfo.UserProfileHash, AppSettingsMgr->bFloydTowerFromGame, window);
		if (status == FloydTower::Status::NotUnlocked)
		{
			const FloydTowerAlert::FloydStats* stats = FloydTowerAlert::LastStats();
			if (stats->isRead && stats->values[(size_t)FloydTowerAlert::Stat::Victories] > 0)
			{
				label = L"GONE";
				return L"Not scheduled. The Floyd Tower showed up already. Try again tomorrow.";
			}

			label = L"LOCKED";
			return L"Not scheduled. Beat Floyd once to unlock it."; // It's not really an unlock it's just a game condition
		}

		if (status == FloydTower::Status::NoSchedule)
		{
			label = NOT_READ;

			if (AppSettingsMgr->bFloydTowerFromGame)
				return L"Open Living Towers to read the schedule.";

			return L"Beat Floyd once, then open Living Towers.";
		}

		char when[32], duration[32];
		std::wstring prefix;
		if (window.start <= now)
		{
			FloydTower::FormatLocalTime(window.end, when, sizeof(when));
			FloydTower::FormatDuration(window.end - now, duration, sizeof(duration));
			label = L"UP, ENDS IN ";
			prefix = L"Up now, ends in ";
		}
		else
		{
			FloydTower::FormatLocalTime(window.start, when, sizeof(when));
			FloydTower::FormatDuration(window.start - now, duration, sizeof(duration));
			label = L"IN ";
			prefix = L"Next in ";
		}

		label = Upper(label + Widen(duration));
		return prefix + Widen(duration) + L" (" + Widen(when) + L").\n\n" MK_BOLD(L"Slot: ") + Widen(FloydTower::SlotName(window.slot));
	}

	std::wstring NotAvailable(const wchar_t* about, Features::Id which)
	{
		return std::wstring(about) + L"\n\n" MK_RED(L"Not available: ") + Features::Explain(which);
	}

	int32_t AttractGet(ModOption& option)
	{
		std::vector<ModListValue> delays = AttractDelays();

		for (int32_t i = 0; i < (int32_t)delays.size(); i++)
		{
			if (AttractMode::FromIni(delays[i].szIniValue) == AttractMode::Delay())
				return i;
		}

		return 0;
	}

	void AttractSet(ModOption& option, int32_t value)
	{
		const char* picked = AttractDelays()[value].szIniValue;
		AttractMode::SetDelay(AttractMode::FromIni(picked));

		CIniReader ini("");
		ini.WriteString((char*)"Patches", (char*)"szAttractModeDelay", (char*)picked);
	}

	void AddAttractOption()
	{
		const wchar_t* about = L"How long you idle on the title screen or main menu before attract mode (ai fight) starts.";

		if (!AttractMode::IsReady())
		{
			AddLiveOption(LivePage, L"ATTRACT MODE", Own(NotAvailable(about, Features::Id::AttractMode)), nullptr, nullptr, false);
			return;
		}

		ModOption attractOption = {};
		attractOption.szTitle = L"ATTRACT MODE";
		attractOption.szDescription = about;
		attractOption.choices = AttractDelays();
		attractOption.needsRestart = false;
		attractOption.liveGet = AttractGet;
		attractOption.liveSet = AttractSet;
		AddMenuOption(LivePage, attractOption);
	}

	int32_t AnnouncerGet(ModOption& option)
	{
		return Announcer::Picked();
	}
	void AnnouncerSet(ModOption& option, int32_t value)
	{
		Announcer::Pick(value);
	}

	ModOption* AddAnnouncerOption()
	{
		const wchar_t* about = L"The announcer's voice.\n"
							   L"GAME: your own setting.\n"
							   L"AUTO: in fights, the announcer of the fighter you play. A fighter without one gets your own setting.\n"
							   L"Or any announcer, everywhere.";
		if (!Features::IsHooked(Features::Id::Announcer) || !Announcer::IsReady())
			return AddLiveOption(LivePage, L"ANNOUNCER", Own(NotAvailable(about, Features::Id::Announcer)), nullptr, nullptr, false);

		ModOption announcerOption = {};
		announcerOption.szTitle = L"ANNOUNCER";
		announcerOption.szDescription = about;

		const std::vector<Announcer::AnnouncerOption>& options = Announcer::Options();

		for (size_t i = 0; i < options.size(); i++)
		{
			ModListValue choice = {};
			choice.szLabel = options[i].szLabel;
			choice.szIniValue = options[i].szValue;
			announcerOption.choices.push_back(choice);
		}

		announcerOption.needsRestart = false;
		announcerOption.liveGet = AnnouncerGet;
		announcerOption.liveSet = AnnouncerSet;
		return AddMenuOption(LivePage, announcerOption);
	}

	void AddFloydFightOption(const wchar_t* title, const wchar_t* about, const std::vector<FloydFight::FloydFightOption>& options,
		LiveGetType* get, LiveSetType* set)
	{
		if (!Features::IsHooked(AppFeature::FloydFight) || !FloydFight::IsReady())
		{
			AddLiveOption(LivePage, title, Own(NotAvailable(about, AppFeature::FloydFight)), nullptr, nullptr, false);
			return;
		}

		ModOption floydFightOption = {};
		floydFightOption.szTitle = title;
		floydFightOption.szDescription = about;

		for (size_t i = 0; i < options.size(); i++)
		{
			ModListValue choice = {};
			choice.szLabel = options[i].szLabel;
			choice.szIniValue = options[i].szValue;
			floydFightOption.choices.push_back(choice);
		}

		floydFightOption.needsRestart = false;
		floydFightOption.liveGet = get;
		floydFightOption.liveSet = set;
		AddMenuOption(LivePage, floydFightOption)->isInGame = true;
	}

	int32_t FloydLevelGet(ModOption& option)
	{
		return FloydFight::PickedLevel();
	}
	void FloydLevelSet(ModOption& option, int32_t value)
	{
		FloydFight::PickLevel(value);
	}
	int32_t FloydRetriesGet(ModOption& option)
	{
		return FloydFight::PickedRetries();
	}
	void FloydRetriesSet(ModOption& option, int32_t value)
	{
		FloydFight::PickRetries(value);
	}

	void AddFloydFightOptions()
	{
		AddFloydFightOption(L"FLOYD DIFFICULTY LEVEL", L"Floyd's AI level from 1 to 19, higher is harder. Applies from his next fight, retries included.\n"
													   L"GAME: the game's own, 13 at first and lower after each loss.",
			FloydFight::LevelOptions(), FloydLevelGet, FloydLevelSet);
		AddFloydFightOption(L"FLOYD RETRIES", L"How many times you can retry after losing to Floyd before he leaves.\n"
											  L"GAME: the game's own, 2.\n"
											  L"NONE: one fight, no retry.",
			FloydFight::RetryOptions(), FloydRetriesGet, FloydRetriesSet);
	}

	void SpawnTowerNow()
	{
		FloydFight::SpawnTower();
		GameMessageBox::Confirm(L"The Floyd Tower shows up the next time you open Living Towers.", nullptr, L"SPAWN FLOYD TOWER NOW");
	}

	void AddSpawnTowerOption()
	{
		const wchar_t* towerNow = L"Spawns today's Floyd Tower the next time you open Living Towers, for as long as the game's own "
								  L"would (1 hour). Requires you to have beaten floyd once at least beforehand.\n";
		bool isTower = Features::IsHooked(AppFeature::FloydFight) && Features::IsHooked(AppFeature::FloydTracking);
		if (!isTower)
		{
			Features::Id missing = AppFeature::FloydFight;
			if (Features::IsHooked(AppFeature::FloydFight))
				missing = AppFeature::FloydTracking;

			AddLiveOption(LivePage, L"SPAWN FLOYD TOWER NOW", Own(NotAvailable(towerNow, missing)), nullptr, nullptr, false);
			return;
		}

		AddActionOption(LivePage, L"SPAWN FLOYD TOWER NOW", towerNow, SpawnTowerNow);
	}

	void SummonIfYes(bool answeredYes)
	{
		if (!answeredYes)
			return;

		const wchar_t* text = L"Not available in this version of the game.";
		FloydTowerAlert::SummonResult result = FloydTowerAlert::Summon();
		if (result == FloydTowerAlert::SummonResult::Summoned)
			text = L"Done. Floyd shows up at the start of your next match where he can.";
		else if (result == FloydTowerAlert::SummonResult::AlreadyDone)
			text = L"All of Floyd's challenges were already done.";
		else if (result == FloydTowerAlert::SummonResult::NoProfile)
			text = L"Your profile isn't loaded yet. Try again from the main menu.";

		GameMessageBox::Confirm(text, nullptr, L"SUMMON FLOYD");
	}

	void AskSummon()
	{
		GameMessageBox::Ask(L"Mark all of Floyd's challenges as done?", SummonIfYes, L"SUMMON FLOYD");
	}

	void WriteMappingsNow()
	{
		std::wstring text = L"Could not write the mappings. Check the console.";
		if (Mappings::Write())
			text = L"Done. Saved as " + Widen(Mappings::FileName()) + L" next to the game.";

		GameMessageBox::Confirm(text, nullptr, L"WRITE MAPPINGS");
	}

	void AddMappingsOption()
	{
		if (!Features::IsHooked(Features::Id::Mappings))
			return;

		AddActionOption(LivePage, L"WRITE MAPPINGS", L"Writes the game's mappings file next to the game for asset tools like FModel and FatalBox.", WriteMappingsNow);
	}

	void AddSummonOption()
	{
		if (!FloydTowerAlert::CanSummon())
			return;

		AddActionOption(LivePage, L"SUMMON FLOYD", L"Marks all of Floyd's challenges as complete. "
												   L"Floyd shows up at the beginning of the next fight.",
			AskSummon);
	}

	std::wstring FloydStatText(FloydTowerAlert::Stat which)
	{
		return std::to_wstring(FloydTowerAlert::LastStats()->values[(size_t)which]);
	}

	void RefreshFloydStat(ModOption& option)
	{
		const FloydTowerAlert::FloydStats* stats = FloydTowerAlert::LastStats();
		if (!stats->isRead)
		{
			std::wstring why = L"Read from your profile when you open Living Towers.";
			if (!Features::IsHooked(AppFeature::FloydTowerAlert))
				why = std::wstring(MK_RED(L"Not available: ")) + Features::Explain(AppFeature::FloydTowerAlert);

			SetInfo(option, NOT_READ, std::wstring(option.szAbout) + L"\n\n" + why);
			return;
		}

		option.showStat(option, *stats);
	}

	void AddFloydStatOption(const wchar_t* title, const wchar_t* about, StatShowType* show)
	{
		ModOption* statOption = AddInfoOption(FloydPage, title, RefreshFloydStat);
		statOption->szAbout = about;
		statOption->showStat = show;
	}

	void RefreshVersion(ModOption& option)
	{
		SetInfo(option, ModVersion(), HookText(L"The %ls version you're running.", HookInfo.szWideName));
	}

	void RefreshGameVersion(ModOption& option)
	{
		//int32_t changelist = 0;
		//if (MK12::GetChangelist)
		//	changelist = MK12::GetChangelist();
		int32_t changelist = VersionInfo::Changelist();

		std::wstring build;
		if (MK12::GetBuildVersion)
			build = MK12::GetBuildVersion();

		std::wstring label = NOT_READ;
		if (changelist)
			label = std::to_wstring(changelist);

		std::wstring text = HookText(L"The game build %ls is running on.", HookInfo.szWideName);
		if (!build.empty())
			text += L"\n\n" MK_BOLD(L"Build: ") + build;

		SetInfo(option, label, text);
	}

	void RefreshErmaccer(ModOption& option)
	{
		SetInfo(option, L"THANKS", L"Thanks to ermaccer for his MK knowledge and his help with the code.");
	}

	void RefreshGhostyface(ModOption& option)
	{
		SetInfo(option, L"THANKS", L"Thanks to ghostyface1337 for his Unreal Engine help and explanations.");
	}

	void OpenAuthorPage()
	{
		ShellExecuteW(nullptr, L"open", AUTHOR_URL, nullptr, nullptr, SW_SHOWNORMAL);
	}

	void ShowWhatsNew()
	{
		GameMessageBox::Confirm(Changelog::Current, nullptr, std::wstring(HookInfo.szWideName) + L" " + ModVersion());
	}

	void AddAboutOptions()
	{
		AddInfoOption(AboutPage, L"VERSION", RefreshVersion);
		AddInfoOption(AboutPage, L"GAME VERSION", RefreshGameVersion);
		AddActionOption(AboutPage, L"MADE BY @THETHINY", HookText(L"%ls is made and maintained by @thethiny. Opens @thethiny on Twitter/X in your browser.", HookInfo.szWideName), OpenAuthorPage); // I have commited a grave sin and forgot to write twitter. Is this what turning 30 is like?
		AddInfoOption(AboutPage, L"ERMACCER", RefreshErmaccer);
		AddInfoOption(AboutPage, L"GHOSTYFACE1337", RefreshGhostyface);
		AddActionOption(AboutPage, L"WHAT'S NEW", L"Shows the changelog for this version.", ShowWhatsNew);
	}

	int32_t LogLevelGet(ModOption& option)
	{
		std::vector<ModListValue> levels = LogLevels();

		int32_t picked = 0;

		for (int32_t i = 0; i < (int32_t)levels.size(); i++)
		{
			if (SettingsMgr->iLogLevel >= atoi(levels[i].szIniValue))
				picked = i;
		}

		return picked;
	}

	void LogLevelSet(ModOption& option, int32_t value)
	{
		SettingsMgr->iLogLevel = atoi(LogLevels()[value].szIniValue);
	}

	std::wstring OnlineIdWhenRead()
	{
		if (OnlineIds::HasOnlineCheck() && !OnlineIds::IsOnline())
			return L"Offline: the game isn't signed in to MK1's servers. It shows once it is.";

		if (OnlineIds::GaveUp())
			return L"The game couldn't sign in online. It shows once it does, back on the main menu.";

		return L"Read from the game as it signs in online, on the main menu."; // When fast boot is off, game loads during the movie
	}

	std::wstring PlatformIdWhenRead()
	{
		return L"Read when your save loads, or on the main menu.";
	}

	void RefreshOnline(ModOption& option)
	{
		std::wstring about = L"Game sign in status.";

		if (!OnlineIds::HasOnlineCheck() || !Features::IsActive(Features::Id::ProfileGetter))
		{
			std::wstring why = MK_RED(L"Needs PROFILE GETTER on.");
			if (Features::IsActive(Features::Id::ProfileGetter))
				why = L"Can't be read in this version of the game.";

			SetInfo(option, NOT_READ, about + L"\n\n" + why);
			return;
		}

		if (OnlineIds::IsOnline())
			SetInfo(option, L"SIGNED IN", about);
		else
			SetInfo(option, L"OFFLINE", about);
	}

	std::wstring KeyValue(ModOption& option)
	{
		return option.readValue();
	}

	void RefreshKeyOption(ModOption& option)
	{
		std::wstring value = option.readValue();
		if (!value.empty())
			SetInfo(option, L"SELECT TO SEE", std::wstring(option.szAbout) + L"\n\n" MK_BOLD(L"Value: ") + Short(value, 160) + L"\n\nCOPY puts the full value on your clipboard.");
		else if (!Features::IsHooked(Features::Id::ProfileGetter))
			SetInfo(option, NOT_READ, NotAvailable(option.szAbout, Features::Id::ProfileGetter));
		else if (!Features::IsActive(Features::Id::ProfileGetter))
			SetInfo(option, NOT_READ, std::wstring(option.szAbout) + L"\n\n" MK_RED(L"Needs PROFILE GETTER on."));
		else
			SetInfo(option, NOT_READ, std::wstring(option.szAbout) + L"\n\nNot read yet, it's read once you're signed in to MK1's servers.");
	}

	void AddKeyOption(const wchar_t* title, const wchar_t* about, TextType* read)
	{
		ModOption* keyOption = AddInfoOption(TokensPage, title, RefreshKeyOption);
		keyOption->szAbout = about;
		keyOption->readValue = read;
		keyOption->copyValue = KeyValue;
	}

	std::wstring AccessToken()
	{
		return Widen(HookMetadata::sUserKeys.szAccessToken.c_str());
	}
	std::wstring PlatformTicket()
	{
		return Widen(HookMetadata::sUserKeys.szPlatformTicket.c_str());
	}

	void RefreshFloydTower(ModOption& option)
	{
		std::wstring about = L"When the Floyd Tower shows up in Living Towers.";

		if (!Features::IsActive(AppFeature::FloydTracking))
		{
			SetInfo(option, NOT_READ, about + L"\n\n" MK_RED(L"Needs FLOYD TRACKING on."));
			return;
		}

		std::wstring label;
		std::wstring text = FloydTowerText(label);
		SetInfo(option, label, about + L"\n\n" + text);
	}

	void RefreshFloydChallenges(ModOption& option)
	{
		const HookMetadata::FloydCluesInfo& floyd = HookMetadata::CurrentFloydInfo;

		const FloydTowerAlert::FloydStats* stats = FloydTowerAlert::LastStats();

		std::wstring about = L"The 10 challenges Floyd's clues point to, numbered like the Floyd tracker.";

		if (!Features::IsActive(AppFeature::FloydTracking) || !floyd.hasClues)
		{
			std::wstring why = MK_RED(L"Needs FLOYD TRACKING on.");
			if (Features::IsActive(AppFeature::FloydTracking))
				why = L"Open Living Towers or start a tower to read them.";

			SetInfo(option, NOT_READ, about + L"\n\n" + why);
			return;
		}

		std::wstring label = std::to_wstring(floyd.Clues.size()) + L" CHALLENGES";
		if (stats->isRead)
			label = std::to_wstring(DoneCount(floyd.Clues, *stats)) + L" OF 10 DONE";

		std::wstring picked = L"\n\n" MK_BOLD(L"Picked at encounter: ") + std::to_wstring(floyd.FloydEncounters);

		uint64_t timesMet = stats->values[(size_t)FloydTowerAlert::Stat::Encounters];
		if (stats->isRead && timesMet != floyd.FloydEncounters)
		{
			label = L"OUT OF DATE";
			picked += L"\n" + Red(L"Open a match to update your stats.");
		}

		SetInfo(option, label, about + L"\n\n" + ChallengeList(floyd.Clues, *stats) + picked);
	}

	void RefreshProfileHash(ModOption& option)
	{
		const HookMetadata::FloydCluesInfo& floyd = HookMetadata::CurrentFloydInfo;

		wchar_t hash[16];
		swprintf_s(hash, L"%08X", floyd.UserProfileHash);

		const wchar_t* label = NOT_READ;
		if (Features::IsActive(AppFeature::FloydTracking) && floyd.hasClues)
			label = hash;

		SetInfo(option, label, L"The hash Floyd's challenges are picked from.");
	}

	std::wstring ProfileHashValue(ModOption& option)
	{
		const HookMetadata::FloydCluesInfo& floyd = HookMetadata::CurrentFloydInfo;
		if (!Features::IsActive(AppFeature::FloydTracking) || !floyd.hasClues)
			return L"";

		wchar_t hash[16];
		swprintf_s(hash, L"%08X", floyd.UserProfileHash);
		return std::wstring(hash);
	}

	void ShowFloydWins(ModOption& option, const FloydTowerAlert::FloydStats& stats)
	{
		SetInfo(option, FloydStatText(FloydTowerAlert::Stat::Victories), L"How many times you beat Floyd. The Floyd Tower only shows up once you have.");
	}

	void ShowTimesMet(ModOption& option, const FloydTowerAlert::FloydStats& stats)
	{
		SetInfo(option, FloydStatText(FloydTowerAlert::Stat::Encounters), L"How many times Floyd showed up.");
	}

	void ShowChallengesDone(ModOption& option, const FloydTowerAlert::FloydStats& stats)
	{
		std::vector<uint8_t> challenges = KnownChallenges(stats);
		std::wstring text = L"Floyd's challenges you completed, out of your 10.\n\n" + ChallengeList(challenges, stats);

		if (!HookMetadata::CurrentFloydInfo.hasClues)
			text += L"\n\nThe ones left show once Floyd's challenges are read: open Living Towers or start a tower.";

		SetInfo(option, std::to_wstring(DoneCount(challenges, stats)) + L" OF 10", text);
	}

	void ShowLastFight(ModOption& option, const FloydTowerAlert::FloydStats& stats)
	{
		uint32_t lastBattle = (uint32_t)stats.values[(size_t)FloydTowerAlert::Stat::LastBattle];
		const wchar_t* label = L"NONE YET";
		if (lastBattle == 9)
			label = L"LOST";
		else if (lastBattle == 12)
			label = L"WON";
		else if (lastBattle == 11)
			label = L"DIDN'T FINISH";

		SetInfo(option, label, L"How your last fight with Floyd went.");
	}

	void ShowNextClue(ModOption& option, const FloydTowerAlert::FloydStats& stats)
	{
		uint32_t since = (uint32_t)(stats.values[(size_t)FloydTowerAlert::Stat::MatchesSinceSeen] % 501);
		if (since < 100)
		{
			std::wstring left = std::to_wstring(100 - since);
			SetInfo(option, L"IN " + left + L"+ FIGHTS", L"At least " + left + L" more fights before Floyd may show up to give you a clue.");
			return;
		}

		std::wstring left = std::to_wstring(500 - since);
		SetInfo(option, L"WITHIN " + left, L"Floyd shows up within the next " + left + L" fights. Even then, it may not be the challenge you need.");
	}

	void AddMenuOptions()
	{
		AddAboutOptions();

		AddCategory(LivePage, L"FLOYD");
		AddFeatureOption(LivePage, AppFeature::FloydTracking);
		AddFeatureOption(LivePage, AppFeature::FloydTowerAlert);
		AddFloydFightOptions();
		AddFeatureOption(LivePage, AppFeature::FightMetadataLog);
		AddSummonOption();
		AddSpawnTowerOption();
		AddCategory(LivePage, L"ONLINE");
		AddFeatureOption(LivePage, Features::Id::ProfileGetter);
		AddFeatureOption(LivePage, Features::Id::Curl);
		AddCategory(LivePage, L"NAMES AND AUDIO");
		AddFeatureOption(LivePage, Features::Id::StringSwap)->isInGame = true;
		AddAnnouncerOption()->isInGame = true;
		AddCategory(LivePage, L"GAME");
		AddAttractOption();
		AddFeatureOption(LivePage, Features::Id::KeepRunning)->isInGame = true;
		AddMappingsOption();

		bool isFloyd = Features::IsHooked(AppFeature::FloydTracking);

		bool isProfile = Features::IsHooked(Features::Id::ProfileGetter);
		AddCategory(LoggingPage, L"CONSOLE");

		ModOption levelOption = {};
		levelOption.szTitle = L"LOG LEVEL";
		levelOption.szDescription = L"How much the console shows.";
		levelOption.choices = LogLevels();
		levelOption.needsRestart = false;
		levelOption.liveGet = LogLevelGet;
		levelOption.liveSet = LogLevelSet;
		AddMenuOption(LoggingPage, levelOption)->isInGame = true;
		AddFlagOption(LoggingPage, L"DEBUG LOGS", L"Shows DEBUG logs whatever the LOG LEVEL is.", SettingsMgr->bDebug)->isInGame = true;
		AddFlagOption(LoggingPage, L"FLOYD DEBUG", L"Shows Floyd dev logs: hash inputs, seeds, and extracted IDs.", SettingsMgr->bFloydDebug, isFloyd, L"FLOYD TRACKING")->isInGame = true;
		AddFlagOption(LoggingPage, L"PROFILE DEBUG", L"Shows profile dev logs: platform, platform ID, and save key.", SettingsMgr->bProfileDebug, isProfile, L"PROFILE GETTER");
		AddFlagOption(LoggingPage, L"DEV LOGS", L"Shows the developers' investigation logs and checks. Some of them only start with the game.", SettingsMgr->bDevLogs);
		AddCategory(LoggingPage, L"FLOOD");
		AddFlagOption(LoggingPage, L"FNAME FLOOD", L"At LOG LEVEL FLOOD, logs every name lookup.", SettingsMgr->Floods.bFName)->isInGame = true;
		AddFlagOption(LoggingPage, L"CURL FLOOD", L"At LOG LEVEL FLOOD, logs every web request.", SettingsMgr->Floods.bCurl);
		AddFlagOption(LoggingPage, L"ENDPOINT FLOOD", L"At LOG LEVEL FLOOD, logs every server endpoint lookup.", SettingsMgr->Floods.bEndpoint);

		HookMetadata::ProfileInfo& info = HookMetadata::UserProfileInfo;
		AddValueOption(AccountPage, L"PLATFORM", L"The platform your profile is on.", &info.Platform, Features::Id::ProfileGetter);
		AddValueOption(AccountPage, L"PLATFORM ID", L"Your account ID on that platform, online or offline.", &info.PlatformId, Features::Id::ProfileGetter, false,
			PlatformIdWhenRead);
		AddInfoOption(AccountPage, L"ONLINE", RefreshOnline);
		AddValueOption(AccountPage, L"HYDRA ID", L"Your MK1 online account ID.", &info.HydraId, Features::Id::ProfileGetter, false, OnlineIdWhenRead);
		AddValueOption(AccountPage, L"WB ID", L"Your WB account ID, when it's linked.", &info.WBId, Features::Id::ProfileGetter, false, OnlineIdWhenRead);

		AddValueOption(TokensPage, L"SAVE KEY", L"The key your save is encrypted with.", &info.SaveKey, Features::Id::ProfileGetter, true);
		AddKeyOption(L"ACCESS TOKEN", L"The key the game signs in to its server with this session.", AccessToken);
		AddKeyOption(L"PLATFORM TICKET", L"What your platform gave the game to sign you in to MK1's servers.", PlatformTicket);

		AddInfoOption(FloydPage, L"FLOYD TOWER", RefreshFloydTower)->isInGame = true;
		AddInfoOption(FloydPage, L"FLOYD CHALLENGES", RefreshFloydChallenges)->isInGame = true;
		AddInfoOption(FloydPage, L"PROFILE HASH", RefreshProfileHash)->copyValue = ProfileHashValue;

		AddFloydStatOption(L"FLOYD WINS", L"How many times you beat Floyd. The Floyd Tower only shows up once you have.", ShowFloydWins);
		AddFloydStatOption(L"TIMES MET FLOYD", L"How many times Floyd showed up.", ShowTimesMet);
		AddFloydStatOption(L"CHALLENGES DONE", L"Floyd's challenges you completed, out of your 10.", ShowChallengesDone);
		AddFloydStatOption(L"LAST FLOYD FIGHT", L"How your last fight with Floyd went.", ShowLastFight);
		AddFloydStatOption(L"NEXT CLUE", L"When Floyd may show up again to give you a clue.", ShowNextClue);
	}

	void RefreshInfoOptions()
	{
		if (bInitialized)
			FloydTowerAlert::Refresh();

		for (size_t i = 0; i < AllOptions.size(); i++)
		{
			ModOption* option = AllOptions[i];
			if (option->IsInfo())
				option->refresh(*option);

			if (option->describe)
				option->describe(*option);
		}
	}

	ModOption* NewHeader(const wchar_t* title)
	{
		ModOption* headerOption = new ModOption;
		headerOption->szTitle = title;
		MenuOptions.push_back(headerOption);
		return headerOption;
	}

	void AddInGamePage()
	{
		ModOption* header = nullptr;

		for (size_t i = 0; i < LivePage.options.size(); i++)
		{
			ModOption* option = LivePage.options[i];
			if (option->IsCategory())
				header = option;
			else if (option->isInGame)
			{
				if (header)
				{
					InGamePage.options.push_back(header);
					InGameDebugPage.options.push_back(header);
				}

				InGamePage.options.push_back(option);
				InGameDebugPage.options.push_back(option);
				header = nullptr;
			}
		}

		ModOption* floydHeader = nullptr;

		for (size_t i = 0; i < FloydPage.options.size(); i++)
		{
			ModOption* option = FloydPage.options[i];
			if (option->IsCategory() || !option->isInGame)
				continue;

			if (!floydHeader)
			{
				floydHeader = NewHeader(L"FLOYD");
				InGamePage.options.push_back(floydHeader);
				InGameDebugPage.options.push_back(floydHeader);
			}

			InGamePage.options.push_back(option);
			InGameDebugPage.options.push_back(option);
		}

		ModOption* loggingHeader = nullptr;

		for (size_t i = 0; i < LoggingPage.options.size(); i++)
		{
			ModOption* option = LoggingPage.options[i];
			if (option->IsCategory() || !option->isInGame)
				continue;

			if (!loggingHeader)
			{
				loggingHeader = NewHeader(L"LOGGING");
				InGameDebugPage.options.push_back(loggingHeader);
			}

			InGameDebugPage.options.push_back(option);
		}
	}

	static ModTab* pendingTab = nullptr;
	static size_t pendingSection = 0;

	int32_t SectionGet(ModOption& option)
	{
		return (int32_t)option.SectionTab->current;
	}
	void SectionSet(ModOption& option, int32_t value)
	{
		pendingTab = option.SectionTab;
		pendingSection = (size_t)value;
	}

	void AddSectionOptions()
	{
		std::vector<ModTab*> tabs = AllTabs();

		for (size_t i = 0; i < tabs.size(); i++)
		{
			ModTab* tab = tabs[i];
			if (tab->pages.size() < 2)
				continue;

			ModOption* section = new ModOption;
			section->szTitle = SECTION_TITLE;
			section->szDescription = L"What this page shows. Left and right to switch it.";
			section->needsRestart = false;

			for (size_t j = 0; j < tab->pages.size(); j++)
			{
				ModListValue choice = {};
				choice.szLabel = tab->pages[j]->szTabKey;
				section->choices.push_back(choice);
			}

			section->SectionTab = tab;
			section->liveGet = SectionGet;
			section->liveSet = SectionSet;
			MenuOptions.push_back(section);

			for (size_t j = 0; j < tab->pages.size(); j++)
			{
				ModPage* tabPage = tab->pages[j];
				bool hasOwnHeader = !tabPage->options.empty() && tabPage->options.front()->IsCategory() && !wcscmp(tabPage->options.front()->szTitle, tabPage->szTabKey);
				if (!hasOwnHeader)
					tabPage->options.insert(tabPage->options.begin(), NewHeader(tabPage->szTabKey));

				tabPage->options.insert(tabPage->options.begin(), section);
			}
		}
	}

	// Plugins

	ModTab* NewPluginTab(const wchar_t* place, const wchar_t* title)
	{
		ModTab* tab = new ModTab();
		tab->szTabKey = title;
		tab->szDescKey = Own(std::wstring(HookInfo.szTextKeyPrefix) + place + title + L"Desc");
		return tab;
	}

	void* AddPluginModsTab(const wchar_t* title)
	{
		ModTab* tab = NewPluginTab(L"Mods", title);
		PluginMenuTabs.push_back(tab);
		return tab;
	}

	void* AddPluginSettingsTab(const wchar_t* title)
	{
		ModTab* tab = NewPluginTab(L"Settings", title);
		PluginSettingsTabs.push_back(tab);
		return tab;
	}

	void* AddPluginPage(void* tab, const wchar_t* title, const wchar_t* description)
	{
		ModPage* tabPage = new ModPage();
		tabPage->szTabKey = title;
		tabPage->szDescription = description;
		((ModTab*)tab)->pages.push_back(tabPage);
		return tabPage;
	}

	void AddPluginCategory(void* page, const wchar_t* title)
	{
		AddCategory(*(ModPage*)page, title);
	}

	void AddPluginFlag(void* page, const wchar_t* title, const wchar_t* description, bool* flag)
	{
		AddFlagOption(*(ModPage*)page, title, description, *flag);
	}

	void AddPluginAction(void* page, const wchar_t* title, const wchar_t* description, TTHActionType* action)
	{
		AddActionOption(*(ModPage*)page, title, description, action);
	}

	std::vector<ModListValue> PluginChoices(const TTHMenuChoice* choices, int32_t choiceCount)
	{
		std::vector<ModListValue> out;

		for (int32_t i = 0; i < choiceCount; i++)
		{
			ModListValue choice = {};
			choice.szLabel = choices[i].szLabel;
			choice.szIniValue = choices[i].szIniValue;
			if (choices[i].szDescription)
				choice.szDescription = choices[i].szDescription;

			out.push_back(choice);
		}

		return out;
	}

	void AddPluginSetting(void* page, const wchar_t* title, const wchar_t* description, const char* iniFile, const char* section,
		const char* key, const TTHMenuChoice* choices, int32_t choiceCount, int32_t defaultValue)
	{
		ModOption* settingOption = new ModOption;
		settingOption->szTitle = title;
		settingOption->szDescription = description;
		settingOption->szIniFile = iniFile;
		settingOption->szSection = section;
		settingOption->szKey = key;
		settingOption->choices = PluginChoices(choices, choiceCount);
		settingOption->defaultValue = defaultValue;
		SettingsOptions.push_back(settingOption);
		((ModPage*)page)->options.push_back(settingOption);
	}

	int32_t PluginChoiceGet(ModOption& option)
	{
		return option.pluginGet();
	}
	void PluginChoiceSet(ModOption& option, int32_t value)
	{
		option.pluginSet(value);
	}

	void AddPluginChoice(void* page, const wchar_t* title, const wchar_t* description, const TTHMenuChoice* choices, int32_t choiceCount,
		TTHChoiceGetType* get, TTHChoiceSetType* set)
	{
		ModOption choiceOption = {};
		choiceOption.szTitle = title;
		choiceOption.szDescription = description;
		choiceOption.choices = PluginChoices(choices, choiceCount);
		choiceOption.needsRestart = false;
		choiceOption.pluginGet = get;
		choiceOption.pluginSet = set;
		choiceOption.liveGet = PluginChoiceGet;
		choiceOption.liveSet = PluginChoiceSet;
		AddMenuOption(*(ModPage*)page, choiceOption);
	}

	void RefreshPluginInfo(ModOption& option)
	{
		wcsncpy_s(option.szInfoLabel, option.pluginText(), _TRUNCATE);
	}

	void AddPluginInfo(void* page, const wchar_t* title, const wchar_t* description, TTHTextType* value)
	{
		ModOption* infoOption = AddInfoOption(*(ModPage*)page, title, RefreshPluginInfo);
		infoOption->szDescription = description;
		infoOption->pluginText = value;
	}

	const TTHMenu* PluginMenu()
	{
		static TTHMenu menu = {};
		menu.AddModsTab = AddPluginModsTab;
		menu.AddSettingsTab = AddPluginSettingsTab;
		menu.AddPage = AddPluginPage;
		menu.AddCategory = AddPluginCategory;
		menu.AddFlag = AddPluginFlag;
		menu.AddAction = AddPluginAction;
		menu.AddSetting = AddPluginSetting;
		menu.AddChoice = AddPluginChoice;
		menu.AddInfo = AddPluginInfo;
		return &menu;
	}

	// TTH Plugins

	std::wstring PluginText(const ModOption& option)
	{
		const TTHPlugins::Plugin* plugin = option.Plugin;

		std::wstring text = L"Version " + Widen(plugin->szVersion.c_str());
		if (!plugin->szAuthor.empty())
			text += L" by " + Widen(plugin->szAuthor.c_str());

		if (!plugin->szPackage.empty())
			text += L". Part of " + Widen(plugin->szPackage.c_str());

		text += L". In TTHPlugins\\" + Widen(plugin->szFile.c_str()) + L".\n\n";

		switch (plugin->current)
		{
		case TTHPlugins::State::Started:
			text += MK_BOLD(L"Running.");
			break;
		case TTHPlugins::State::Off:
			text += MK_BOLD(L"Off.");
			break;
		case TTHPlugins::State::Failed:
			text += Red(L"Failed. " + Widen(plugin->szReason.c_str()));
			break;
		default:
			text += Red(L"Didn't start. " + Widen(plugin->szReason.c_str()));
			break;
		}

		for (size_t i = 0; i < plugin->notes.size(); i++)
			text += L"\n" + Widen(plugin->notes[i].c_str()) + L".";

		std::vector<std::string> conflicts = TTHPlugins::Conflicts(plugin);
		for (size_t i = 0; i < conflicts.size(); i++)
			text += L"\n" + Red(Widen(conflicts[i].c_str()) + L".");

		std::vector<std::wstring> needs;
		for (size_t i = 0; i < plugin->needs.size(); i++)
		{
			std::wstring need = Widen(TTHPlugins::NeedText(plugin, i).c_str());
			if (TTHPlugins::GetNeedState(plugin, i) == TTHPlugins::NeedState::Ready)
				needs.push_back(Green(need));
			else
				needs.push_back(Red(need));
		}

		if (!needs.empty())
			text += L"\n\n" MK_BOLD(L"Needs: ") + JoinNames(needs) + L".";

		if (option.value != option.startValue)
			text += L"\n\n" MK_BOLD(L"Restart to apply.");

		return text + L"\n\nTurning it off stops it from loading after a restart.";
	}

	void DescribePlugin(ModOption& option)
	{
		option.szInfoText = PluginText(option);
		option.szDescription = option.szInfoText.c_str();
	}

	void RefreshBrokenPlugin(ModOption& option)
	{
		wcsncpy_s(option.szInfoLabel, L"FAILED", _TRUNCATE);
	}

	void RefreshDuplicatePlugin(ModOption& option)
	{
		wcsncpy_s(option.szInfoLabel, L"DUPLICATE", _TRUNCATE);
	}

	void AddPluginOption(const TTHPlugins::Plugin* plugin)
	{
		std::string name = TTHPlugins::DisplayName(plugin);

		if (!TTHPlugins::HasSwitch(plugin))
		{
			OptionType* refresh = RefreshBrokenPlugin;
			std::wstring state = Red(L"Failed. " + Widen(plugin->szReason.c_str()));
			if (plugin->current == TTHPlugins::State::Duplicate)
			{
				refresh = RefreshDuplicatePlugin;
				state = MK_BOLD(L"Not loaded. ") + Widen(plugin->szReason.c_str()) + L".";
			}

			ModOption* brokenOption = AddInfoOption(PluginsPage, Own(Upper(Widen(name.c_str()))), refresh);
			brokenOption->szDescription = Own(L"In TTHPlugins\\" + Widen(plugin->szFile.c_str()) + L".\n\n" + state);
			return;
		}

		ModOption pluginOption = {};
		pluginOption.szTitle = Own(Upper(Widen(name.c_str())));
		pluginOption.szSection = StateFile::PLUGINS;
		pluginOption.szKey = plugin->szId.c_str();
		pluginOption.choices = OffOn();
		pluginOption.defaultValue = ON;
		pluginOption.Plugin = plugin;
		pluginOption.describe = DescribePlugin;
		AddModOption(PluginsPage, pluginOption);
	}

	void AddPluginOptions()
	{
		if (!TTHPlugins::Count())
		{
			AddNoModsOption(PluginsPage, L"Put TTH plugins (.ttp files) in Win64\\TTHPlugins, next to the mod. Each one can be turned off here.");
			PluginsPage.options.back()->szTitle = L"NO PLUGINS YET";
			return;
		}

		/*for (int i = 0; i < TTHPlugins::Count(); i++)
		{
			const TTHPlugins::Plugin* plugin = TTHPlugins::Get(i);

			std::string name = plugin->szName;
			if (name.empty())
				name = plugin->szFile;

			if (plugin->szId.empty())
			{
				ModOption* brokenOption = AddInfoOption(PluginsPage, Own(Upper(Widen(name.c_str()))), RefreshBrokenPlugin);
				brokenOption->szDescription = Own(L"In TTHPlugins\\" + Widen(plugin->szFile.c_str()) + L".\n\n" + Red(L"Failed. " + Widen(plugin->szReason.c_str())));
				continue;
			}

			ModOption pluginOption = {};
			pluginOption.szTitle = Own(Upper(Widen(name.c_str())));
			pluginOption.szSection = StateFile::PLUGINS;
			pluginOption.szKey = plugin->szId.c_str();
			pluginOption.choices = OffOn();
			pluginOption.defaultValue = ON;
			pluginOption.Plugin = plugin;
			pluginOption.describe = DescribePlugin;
			AddModOption(PluginsPage, pluginOption);
		}*/

		std::vector<std::string> packages = TTHPlugins::Packages();

		for (size_t i = 0; i < packages.size(); i++)
		{
			AddCategory(PluginsPage, Own(Upper(Widen(packages[i].c_str()))));

			for (int j = 0; j < TTHPlugins::Count(); j++)
			{
				if (TTHPlugins::Get(j)->szPackage == packages[i])
					AddPluginOption(TTHPlugins::Get(j));
			}
		}

		if (!packages.empty())
			AddCategory(PluginsPage, L"STANDALONE");

		for (int i = 0; i < TTHPlugins::Count(); i++)
		{
			if (TTHPlugins::Get(i)->szPackage.empty())
				AddPluginOption(TTHPlugins::Get(i));
		}
	}

	void Init(bool withMods)
	{
		AddSettingsOptions();

		if (withMods)
			AddModOptions();

		AddPluginOptions();
		AddMenuOptions();
		AddInGamePage();
		AddSectionOptions();

		std::vector<ModPage*> pages = AllPages();

		for (size_t i = 0; i < pages.size(); i++)
		{
			for (size_t j = 0; j < pages[i]->options.size(); j++)
			{
				ModOption* option = pages[i]->options[j];

				bool isKnown = false;
				for (size_t k = 0; k < AllOptions.size() && !isKnown; k++)
				{
					if (AllOptions[k] == option)
						isKnown = true;
				}

				if (!isKnown)
					AllOptions.push_back(option);
			}
		}

		for (size_t i = 0; i < AllOptions.size(); i++)
		{
			if (AllOptions[i]->IsIni())
				AllOptions[i]->value = AllOptions[i]->startValue = ReadValue(*AllOptions[i]);
		}

		RefreshInfoOptions();
		bInitialized = true;
	}

	bool IsReady()
	{
		return menuBuilt;
	}

	bool IsAvailable()
	{
		return bInitialized;
	}

	bool HasOwnMenu()
	{
		return bInitialized;
	}

	void SetOwnMenu(bool isOpen)
	{
		ownMenuOpen = isOpen;
	}

	static std::wstring modVersionText;
	static std::wstring ownVersionText;
	static MK12UE::FString OwnVersion = { nullptr, 0, 0 };

	void SetModVersion(const char* version)
	{
		modVersionText.assign(version, version + strlen(version));
	}

	const std::wstring& ModVersion()
	{
		return modVersionText;
	}

	MK12UE::FString* VersionText(MK12UE::FString* gameVersion)
	{
		if (!ownMenuOpen || modVersionText.empty())
			return gameVersion;

		ownVersionText = std::wstring(HookInfo.szWideName) + L" " + modVersionText;
		OwnVersion.Data = &ownVersionText[0];
		OwnVersion.Count = (int32_t)ownVersionText.size() + 1;
		OwnVersion.Max = (int32_t)ownVersionText.size() + 1;
		return &OwnVersion;
	}

	int32_t __fastcall GetValue(void* context, int64_t*)
	{
		ModOption& option = *(ModOption*)context;
		if (option.IsLive())
			return option.liveGet(option);

		return option.value;
	}

	void __fastcall SetValue(void* context, int32_t* value, int64_t*)
	{
		ModOption& option = *(ModOption*)context;
		if (!value || *value < 0 || *value >= (int32_t)option.choices.size() || (option.IsIni() && *value == option.value))
			return;

		option.value = *value;
		if (option.IsInfo())
			return;

		if (option.IsLive())
		{
			option.liveSet(option, *value);
			return;
		}

		WriteValue(option);

		if (option.needsRestart)
			lastChangeTick = GetTickCount64();
	}

	int32_t __fastcall GetDefault(void* context)
	{
		return ((ModOption*)context)->defaultValue;
	}

	MK12::FSettingsOption* FindGameOption(MK12::USettingsScreen* screen, int32_t type, const wchar_t* key)
	{
		if (MK12::FSettingsOption* Static = MK12::FindStaticOption(key, type))
			return Static;

		for (int32_t i = 0; screen && i < screen->Pages.ElementsCount; i++)
		{
			MK12::FSettingsPage& settingsPage = screen->Pages.Data[i];

			for (int32_t j = 0; j < settingsPage.Count; j++)
			{
				MK12::FSettingsOption* gameOption = settingsPage.Options[j];
				if (gameOption && gameOption->Type == type && gameOption->Key && !wcscmp(gameOption->Key, key))
					return gameOption;
			}
		}

		return nullptr;
	}

	bool __fastcall ActivateOption(void* context, void*)
	{
		ModOption& option = *(ModOption*)context;
		if (option.action)
			option.action();

		return true;
	}

	struct OptionTemplates {
		MK12::FSettingsOption* lpList = nullptr;
		MK12::FSettingsOption* lpCategory = nullptr;
		MK12::FSettingsOption* lpLink = nullptr;
	};

	MK12::FSettingsOption* BuildGameOption(ModOption& option, int32_t id, const OptionTemplates& from)
	{
		GameOptionCopy* game = new GameOptionCopy;
		GameOptions.push_back(game);

		bool isLink = option.IsAction() && from.lpLink;

		size_t size = MK12::FSettingsListOption::Size;
		void* templateOption = from.lpList;
		if (option.IsCategory())
		{
			size = MK12::FSettingsOption::Size;
			templateOption = from.lpCategory;
		}
		else if (isLink)
		{
			size = MK12::FSettingsLinkOption::Size;
			templateOption = from.lpLink;
		}

		game->lpMemory = new char[size];
		memcpy(game->lpMemory, templateOption, size);

		MK12::FSettingsOption* gameOption = (MK12::FSettingsOption*)game->lpMemory;
		gameOption->Table = HookInfo.szTextTable;
		gameOption->Key = option.szTitle;
		gameOption->bLocalizedTitle = false;
		gameOption->Id = id;
		memset(gameOption->Callbacks, 0, sizeof(gameOption->Callbacks));

		if (isLink)
		{
			MK12::FSettingsLinkOption* link = (MK12::FSettingsLinkOption*)gameOption;
			link->Activate = ActivateOption;
			link->Context = &option;
			return gameOption;
		}

		if (option.IsAction())
		{
			option.choices.clear();
			ModListValue choice = {};
			choice.szLabel = L"UNAVAILABLE";
			choice.szDescription = L"This version of the game has no buttons to copy.";
			option.choices.push_back(choice);
		}

		if (!option.IsCategory())
		{
			for (int32_t i = 0; i < (int32_t)option.choices.size(); i++)
			{
				const wchar_t* text = option.choices[i].szDescription;
				if (text && *text && option.szDescription && *option.szDescription)
					text = Own(L"\n\n" + std::wstring(text));

				MK12::FSettingsListValue value = { nullptr, option.choices[i].szLabel, text, i, false };
				game->values.push_back(value);
			}

			MK12::FSettingsListOption* list = (MK12::FSettingsListOption*)gameOption;
			list->Values.Data = game->values.data();
			list->Values.ElementsCount = (int32_t)game->values.size();
			list->Values.Size = (int32_t)game->values.size();
			list->bLocalizedValues = false;
			list->bSkipLast = false;
			list->Get = GetValue;
			list->GetContext = &option;
			list->Set = SetValue;
			list->SetContext = &option;
			list->Default = GetDefault;
			list->DefaultContext = &option;
		}

		return gameOption;
	}

	bool Build(MK12::USettingsScreen* screen)
	{
		OptionTemplates from;
		from.lpList = FindGameOption(screen, MK12::SettingsOptionType::List, LIST_TEMPLATE_KEY);
		from.lpCategory = FindGameOption(screen, MK12::SettingsOptionType::Category, CATEGORY_TEMPLATE_KEY);
		if (!from.lpList || !from.lpCategory)
		{
			printfError("Mod Settings: Couldn't find the game's rows to copy, no %ls tab", HookInfo.szSettingsTab); // The mod works by cloning the game's settings
			return false;
		}

		for (size_t i = 0; i < _countof(LINK_TEMPLATE_KEYS) && !from.lpLink; i++)
			from.lpLink = FindGameOption(screen, MK12::SettingsOptionType::Link, LINK_TEMPLATE_KEYS[i]);

		if (!from.lpLink)
			printfWarning("Mod Settings: Couldn't find the game's buttons to copy, MODS has no buttons"); // TODO: Replace with creating our own button instead of cloning one

		int32_t id = HookInfo.firstOptionId;

		std::vector<ModPage*> pages = AllPages();

		for (size_t i = 0; i < pages.size(); i++)
		{
			for (size_t j = 0; j < pages[i]->options.size(); j++)
				pages[i]->gameOptions.push_back(BuildGameOption(*pages[i]->options[j], id++, from));
		}

		return true;
	}

	template <typename T>
	T& AddSlot(MK12UE::TArray<T>& array)
	{
		int32_t index = array.ElementsCount++;

		if (array.ElementsCount > array.Size)
			MK12::GrowArray(&array);

		return array.Data[index];
	}

	MK12::FSettingsPage GamePage(const ModPage& tabPage)
	{
		MK12::FSettingsPage out = { (MK12::FSettingsOption**)tabPage.gameOptions.data(), (int32_t)tabPage.gameOptions.size(), 0 };
		return out;
	}

	void AddPage(MK12::USettingsScreen* screen, ModTab& tab)
	{
		if (ShownTabs.empty())
			firstOwnPage = screen->Pages.ElementsCount;

		activeScreen = screen;

		int32_t keyCount = (int32_t)wcslen(tab.szDescKey) + 1;

		MK12UE::FString key = { nullptr, 0, 0 };
		MK12::StringReserve(&key, keyCount);
		memcpy(key.Data, tab.szDescKey, keyCount * sizeof(wchar_t));
		key.Count = keyCount;

		AddSlot(screen->Pages) = GamePage(*tab.Shown());
		AddSlot(screen->PageDescriptions) = key;
		AddedTabs.push_back(&tab);
		ShownTabs.push_back(&tab);
	}

	void DropGamePages(MK12::USettingsScreen* screen)
	{
		for (int32_t i = 0; i < screen->PageDescriptions.ElementsCount; i++)
		{
			if (screen->PageDescriptions.Data[i].Data)
				MK12::MemoryFree(screen->PageDescriptions.Data[i].Data);
		}

		screen->PageDescriptions.ElementsCount = 0;
		screen->Pages.ElementsCount = 0;
	}

	bool EnsureBuilt(MK12::USettingsScreen* screen)
	{
		if (!bInitialized || menuBuildFailed)
			return false;

		if (!menuBuilt)
		{
			menuBuilt = Build(screen);
			menuBuildFailed = !menuBuilt && screen;
		}

		return menuBuilt;
	}

	void OnPagesBuilt(MK12::USettingsScreen* screen)
	{
		AddedTabs.clear();
		ShownTabs.clear();

		if (!screen || !MK12::GrowArray || !EnsureBuilt(screen))
			return;

		if (ownMenuOpen && MK12::MemoryFree)
		{
			DropGamePages(screen);
			RefreshInfoOptions();
			std::vector<ModTab*> tabs = Entries(MenuTabs());

			for (size_t i = 0; i < tabs.size(); i++)
			{
				if (!tabs[i]->Shown()->options.empty())
					AddPage(screen, *tabs[i]);
			}

			return;
		}

		std::vector<ModTab*> tabs = Entries(SettingsTabs());

		for (size_t i = 0; i < tabs.size(); i++)
			AddPage(screen, *tabs[i]);
	}

	void ToGameText(MK12UE::FText* out, const wchar_t* text)
	{
		int32_t count = (int32_t)wcslen(text) + 1;
		MK12UE::FString string = { (wchar_t*)text, count, count };
		MK12::TextFromString(out, &string);
	}

	bool TitleMatches(const ModOption* option, const wchar_t* title, size_t length)
	{
		return wcslen(option->szTitle) == length && !wcsncmp(option->szTitle, title, length);
	}

	const ModOption* FindOption(const wchar_t* title, size_t length)
	{
		for (size_t i = 0; i < ShownTabs.size(); i++)
		{
			const ModTab* tab = ShownTabs[i];

			for (size_t j = 0; j < tab->pages.size(); j++)
			{
				const ModPage* tabPage = tab->pages[j];

				for (size_t k = 0; k < tabPage->options.size(); k++)
				{
					if (TitleMatches(tabPage->options[k], title, length))
						return tabPage->options[k];
				}
			}
		}

		for (size_t i = 0; i < AllOptions.size(); i++)
		{
			if (TitleMatches(AllOptions[i], title, length))
				return AllOptions[i];
		}

		return nullptr;
	}

	bool FindText(MK12UE::FText* out, const wchar_t* table, const wchar_t* key)
	{
		if (!key)
			return false;

		if (table != HookInfo.szTextTable)
		{
			const wchar_t* text = nullptr;

			std::vector<ModTab*> tabs = ShownTabs;

			std::vector<ModTab*> all = AllTabs();
			tabs.insert(tabs.end(), all.begin(), all.end());
			tabs.insert(tabs.end(), SplitTabs.begin(), SplitTabs.end());

			for (size_t i = 0; i < tabs.size(); i++)
			{
				if (!text && key[0] == L'M' && !wcscmp(key, tabs[i]->szDescKey))
					text = tabs[i]->Shown()->szDescription;
			}

			if (ownMenuOpen && key[0] == L'S' && !wcscmp(key, MENU_TITLE_KEY))
				text = HookInfo.szMainMenuEntry;

			if (!text)
				return false;

			ToGameText(out, text);
			return true;
		}

		size_t length = wcslen(key);

		size_t suffixLength = wcslen(DESCRIPTION_SUFFIX);
		bool isDescription = length > suffixLength && !wcscmp(key + length - suffixLength, DESCRIPTION_SUFFIX);
		size_t titleLength = length;
		if (isDescription)
			titleLength = length - suffixLength;

		const ModOption* option = FindOption(key, titleLength);

		const wchar_t* text = L"";
		if (option && !isDescription)
			text = option->szTitle;
		else if (option && option->szDescription)
			text = option->szDescription;

		ToGameText(out, text);
		return true;
	}

	void CopyTabs(void* out, MK12::FSettingsTab* tabs, int32_t count, int32_t extraA, int32_t extraB)
	{
		if (AddedTabs.empty())
		{
			MK12::SettingsCopyTabs(out, tabs, count, extraA, extraB);
			return;
		}

		std::vector<MK12::FSettingsTab> withOurs;

		if (!ownMenuOpen)
			withOurs.assign(tabs, tabs + count);

		size_t firstOurs = withOurs.size();

		for (size_t i = 0; i < AddedTabs.size(); i++)
		{
			MK12::FMenuEntry entry = {};
			MK12::FMenuEntryCallback noCallback;

			MK12::MenuEntryConstruct(&entry, AddedTabs[i]->szTabKey, &noCallback);
			entry.bLocalized = false;

			MK12::FSettingsTab tab = {};
			withOurs.push_back(tab);
			MK12::SettingsTabConstruct(&withOurs.back(), &entry, HookInfo.settingsTabOrder + (int32_t)i);
		}

		AddedTabs.clear();

		MK12::SettingsCopyTabs(out, withOurs.data(), (int32_t)withOurs.size(), extraA, extraB);

		for (size_t i = firstOurs; i < withOurs.size(); i++)
			MK12::SettingsTabDestruct(&withOurs[i]);
	}

	bool HasSections()
	{
		return MK12::SettingsUnfocusRow && MK12::SettingsShowPage && MK12::SettingsRefreshFooter;
	}

	MK12::USettingsScreen* ScreenUp()
	{
		if (activeScreen && activeScreen->bOpen)
			return activeScreen;

		return nullptr;
	}

	ModTab* TabOnScreen(MK12::USettingsScreen* screen)
	{
		int32_t index = screen->CurrentPage - firstOwnPage;
		if (index < 0 || index >= (int32_t)ShownTabs.size())
			return nullptr;

		return ShownTabs[index];
	}

	void ShowSection(MK12::USettingsScreen* screen, ModTab& tab, size_t section)
	{
		MK12::SettingsUnfocusRow(screen);
		tab.current = section;
		screen->Pages.Data[screen->CurrentPage] = GamePage(*tab.Shown());
		MK12::SettingsShowPage(screen);
		if (MK12::SettingsFocusRows && !screen->bNoRowFocusA && !screen->bNoRowFocusB && !screen->bNoRowFocusC)
			MK12::SettingsFocusRows(screen, true);

		MK12::SettingsRefreshFooter(screen);
	}

	void TickSections()
	{
		ModTab* tab = pendingTab;
		pendingTab = nullptr;
		if (!tab || !HasSections())
			return;

		MK12::USettingsScreen* screen = ScreenUp();
		if (screen && TabOnScreen(screen) == tab && pendingSection < tab->pages.size() && pendingSection != tab->current)
			ShowSection(screen, *tab, pendingSection);
	}

	constexpr uint32_t	COPY_INPUT		= 0x40;
	constexpr uint8_t	COPY_INPUT_BIT	= 6;

	ModOption* FocusedOwnOption(MK12::USettingsScreen* screen)
	{
		if (!screen || screen != ScreenUp())
			return nullptr;

		ModTab* tab = TabOnScreen(screen);
		if (!tab)
			return nullptr;

		const ModPage* tabPage = tab->Shown();

		int32_t index = screen->FocusedRow;
		if (index < 0 || index >= (int32_t)tabPage->options.size())
			return nullptr;

		return tabPage->options[index];
	}

	std::wstring CopyText(ModOption* option)
	{
		if (!option || !option->copyValue)
			return L"";

		return option->copyValue(*option);
	}

	bool ToClipboard(const std::wstring& text)
	{
		if (!OpenClipboard(nullptr))
			return false;

		EmptyClipboard();
		size_t bytes = (text.size() + 1) * sizeof(wchar_t);
		HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);

		bool isDone = false;

		if (memory)
		{
			memcpy(GlobalLock(memory), text.c_str(), bytes);
			GlobalUnlock(memory);
			isDone = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
			if (!isDone)
				GlobalFree(memory);
		}

		CloseClipboard();
		return isDone;
	}

	template <typename T>
	T* AppendRaw(MK12UE::TArray<T>& array)
	{
		if (array.ElementsCount >= array.Size)
		{
			int32_t max = array.ElementsCount + 4;
			T* data = (T*)MK12::Realloc(array.Data, (size_t)max * sizeof(T), 0);
			if (!data)
				return nullptr;

			array.Data = data;
			array.Size = max;
		}

		T* slot = &array.Data[array.ElementsCount++];
		memset(slot, 0, sizeof(T));
		return slot;
	}

	void OnFooterBuilt(MK12::USettingsScreen* screen, MK12UE::TArray<MK12UE::FText>* labels, void* focusedRow, MK12UE::TArray<uint8_t>* bits)
	{
		if (!labels || !bits || !focusedRow || !MK12::PromptText || !MK12::Realloc || !MK12::TextFromString)
			return;

		ModOption* option = FocusedOwnOption(screen);
		if (CopyText(option).empty())
			return;

		MK12UE::FText label = GameMessageBox::ToGameText(GameMessageBox::MessageText(L"COPY"));

		MK12UE::FText* prompt = AppendRaw(*labels);
		uint8_t* bit = nullptr;
		if (prompt)
			bit = AppendRaw(*bits);

		if (prompt && bit)
		{
			MK12::PromptText(prompt, COPY_INPUT, &label);
			*bit = COPY_INPUT_BIT;
		}
		else if (prompt)
			labels->ElementsCount--;

		label.Release();
	}

	void TickCopy(MK12::FPlayerInput* input)
	{
		uint32_t pressed = input->Down & ~input->Previous & COPY_INPUT;
		if (!pressed)
			return;

		ModOption* option = FocusedOwnOption(activeScreen);
		std::wstring text = CopyText(option);
		if (text.empty())
			return;

		input->Previous |= pressed;

		if (ToClipboard(text))
			GameToast::Show(GameMessageBox::MessageText(L"Copied"), GameMessageBox::MessageText(std::wstring(option->szTitle) + L" is on your clipboard."), nullptr);
	}

	bool HasInGameRows()
	{
		return menuBuilt && !InGameDebugPage.options.empty() && MK12::MemoryFree && MK12::GrowArray;
	}

	void OnPausePanelSetUp(MK12::USettingsScreen* screen)
	{
		if (!screen || !HasInGameRows())
			return;

		if (MK12::SettingsUnfocusRow)
			MK12::SettingsUnfocusRow(screen);

		DropGamePages(screen);
		AddedTabs.clear();
		ShownTabs.clear();
		RefreshInfoOptions();
		MK12::USettingsScreen* active = activeScreen;

		ModTab* inGame = &InGameTab;
		if (SettingsMgr->bDebug || InGamePage.options.empty())
			inGame = &InGameDebugTab;

		AddPage(screen, *inGame);
		activeScreen = active;
		AddedTabs.clear();
		screen->CurrentPage = 0;

		if (MK12::SettingsShowPage && MK12::SettingsRefreshFooter)
		{
			MK12::SettingsShowPage(screen);
			MK12::SettingsRefreshFooter(screen);
		}
	}

	std::vector<int32_t> RestartValues()
	{
		std::vector<int32_t> values;

		for (size_t i = 0; i < AllOptions.size(); i++)
		{
			if (AllOptions[i]->IsIni() && AllOptions[i]->needsRestart)
				values.push_back(AllOptions[i]->value);
		}

		return values;
	}

	bool NeedsRestart()
	{
		for (size_t i = 0; i < AllOptions.size(); i++)
		{
			const ModOption* option = AllOptions[i];
			if (option->IsIni() && option->needsRestart && option->value != option->startValue)
				return true;
		}

		return false;
	}

	std::wstring RelaunchUrl()
	{
		const wchar_t* commandLine = GetCommandLineW();
		const wchar_t* epicApp = nullptr;
		if (commandLine)
			epicApp = wcsstr(commandLine, L"-epicapp=");

		if (!epicApp)
			return STEAM_RELAUNCH_URL;

		epicApp += wcslen(L"-epicapp=");

		std::wstring app;

		while (*epicApp && *epicApp != L' ' && *epicApp != L'"')
			app += *epicApp++;

		return L"com.epicgames.launcher://apps/" + app + L"?action=launch&silent=true";
	} // TODO: Move these to a shared helper and possibly eliminate them entirely

	std::wstring WriteRestartScript(const std::wstring& beforeStart)
	{
		std::wstring script = L"Wait-Process -Id " + std::to_wstring(GetCurrentProcessId()) + L" -ErrorAction SilentlyContinue\r\n"
			+ beforeStart + L"Start-Process " + PowerShellQuoted(RelaunchUrl()) + L"\r\n";
		wchar_t temp[MAX_PATH] = {};
		if (!GetTempPathW(MAX_PATH, temp))
			return L"";

		std::wstring path = std::wstring(temp) + ModFiles::RestartScript(); // TODO: Replace with ue-level restart

		int size = WideCharToMultiByte(CP_UTF8, 0, script.c_str(), (int)script.size(), nullptr, 0, nullptr, nullptr);
		std::string bytes = "\xEF\xBB\xBF" + std::string(size, '\0');
		if (size > 0)
			WideCharToMultiByte(CP_UTF8, 0, script.c_str(), (int)script.size(), &bytes[3], size, nullptr, nullptr);

		HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE)
			return L"";

		DWORD written = 0;
		bool isOk = WriteFile(file, bytes.data(), (DWORD)bytes.size(), &written, nullptr) && written == bytes.size();
		CloseHandle(file);
		if (!isOk)
			return L"";

		return path;
	}

	void Restart(const std::wstring& beforeStart)
	{
		std::wstring scriptPath;
		if (MK12::lpEngineExitRequested)
			scriptPath = WriteRestartScript(beforeStart);

		if (scriptPath.empty())
		{
			GameMessageBox::Confirm(L"Couldn't restart the game. Close it and start it again to apply the changes.", nullptr, HookInfo.szWideName);
			return;
		}

		std::wstring command = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + scriptPath + L"\"";

		STARTUPINFOW startup = { sizeof(startup) };

		PROCESS_INFORMATION process = {};
		if (!CreateProcessW(nullptr, &command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr, nullptr, &startup, &process))
		{
			printfError("Mod Settings: Couldn't start the restart helper (%lu)", GetLastError());
			GameMessageBox::Confirm(L"Couldn't restart the game. Close it and start it again to apply the changes.", nullptr, HookInfo.szWideName);
			return;
		}

		CloseHandle(process.hThread);
		CloseHandle(process.hProcess);

		printfInfo("Mod Settings: Restarting the game");
		uint8_t exitRequested = 1;
		GamePatcher->WriteTransient(MK12::lpEngineExitRequested, &exitRequested, sizeof(exitRequested), "EngineExit");
	}

	void OnScreenOpened()
	{
		openScreens++;
	}

	void OnScreenClosed()
	{
		if (openScreens > 0)
			openScreens--;

		if (!openScreens)
		{
			activeScreen = nullptr;
			pendingTab = nullptr;
		}
	}

	void OnInputUpdate(MK12::FPlayerInput* input)
	{
		if (!input)
			return;

		TickSections();
		TickCopy(input);

		if (!activeScreen || !lastChangeTick || activeScreen->CurrentPage < firstOwnPage)
			return;

		if ((input->Down & ~input->Previous) & MK12::MessageBoxInput::Confirm)
			askNow = true;
	}

	constexpr ULONGLONG OVERLAY_REFRESH_MS	= 500;
	constexpr ULONGLONG OVERLAY_IDLE_MS		= 1000;

	struct OverlayChange {
		const void*	id;
		int32_t		value;
	};

	static SRWLOCK						OverlayLock		= SRWLOCK_INIT;
	static std::vector<OverlayPage>		OverlayCopy;
	static std::vector<OverlayChange>	OverlayChanges;
	static ULONGLONG					overlayAskedAt	= 0;

	std::string OverlayText(const std::wstring& text)
	{
		static const wchar_t* escapes[][2] = { { L"&lt;", L"<" }, { L"&gt;", L">" }, { L"&amp;", L"&" } };
		std::wstring out;
		bool inTag = false;

		for (size_t i = 0; i < text.size(); i++)
		{
			wchar_t character = text[i];
			if (character == L'<')
				inTag = true;
			else if (character == L'>')
				inTag = false;
			else if (!inTag)
				out += character;
		}

		for (size_t i = 0; i < _countof(escapes); i++)
		{
			const wchar_t* from = escapes[i][0];

			for (size_t position = out.find(from); position != std::wstring::npos; position = out.find(from, position + 1))
				out.replace(position, wcslen(from), escapes[i][1]);
		}

		int size = WideCharToMultiByte(CP_UTF8, 0, out.c_str(), (int)out.size(), nullptr, 0, nullptr, nullptr);
		std::string narrow(size, '\0');
		if (size > 0)
			WideCharToMultiByte(CP_UTF8, 0, out.c_str(), (int)out.size(), &narrow[0], size, nullptr, nullptr);

		return narrow;
	}

	OverlayRow ToOverlay(ModOption& option)
	{
		OverlayRow out;
		out.id = &option;
		out.szTitle = OverlayText(option.szTitle);
		if (option.IsInfo())
			out.szText = OverlayText(option.szInfoText);
		else if (option.szDescription)
			out.szText = OverlayText(option.szDescription);

		out.isCategory = option.IsCategory();
		out.isAction = option.IsAction();

		if (option.IsInfo())
			out.szValue = OverlayText(option.szInfoLabel);
		else if (option.IsLive() && option.liveGet)
		{
			out.picked = option.liveGet(option);

			for (size_t i = 0; i < option.choices.size(); i++)
				out.choices.push_back(OverlayText(option.choices[i].szLabel));
		}
		else if (option.IsIni() && option.value >= 0 && option.value < (int32_t)option.choices.size())
		{
			out.szValue = OverlayText(option.choices[option.value].szLabel);
			if (option.needsRestart)
				out.szValue += " (change it in game)";
		}

		return out;
	}

	void TickOverlay()
	{
		std::vector<OverlayChange> changes;
		AcquireSRWLockExclusive(&OverlayLock);
		changes.swap(OverlayChanges);

		ULONGLONG askedAt = overlayAskedAt;
		ReleaseSRWLockExclusive(&OverlayLock);

		for (size_t i = 0; i < changes.size(); i++)
		{
			ModOption* option = nullptr;
			for (size_t j = 0; j < AllOptions.size() && !option; j++)
			{
				if (AllOptions[j] == changes[i].id)
					option = AllOptions[j];
			}

			if (!option)
				continue;

			int32_t value = changes[i].value;
			if (value < 0 && option->action)
				option->action();
			else if (value >= 0 && option->liveSet && value < (int32_t)option->choices.size())
				option->liveSet(*option, value);
		}

		static ULONGLONG lastCopy = 0;

		ULONGLONG now = GetTickCount64();
		if (!bInitialized || now - askedAt > OVERLAY_IDLE_MS || (changes.empty() && now - lastCopy < OVERLAY_REFRESH_MS))
			return;

		lastCopy = now;
		RefreshInfoOptions();

		std::vector<OverlayPage> pages;

		std::vector<ModTab*> tabs = MenuTabs();

		for (size_t i = 0; i < tabs.size(); i++)
		{
			ModTab* tab = tabs[i];

			for (size_t j = 0; j < tab->pages.size(); j++)
			{
				ModPage* tabPage = tab->pages[j];

				std::wstring title = tab->szTabKey;
				if (tab->pages.size() > 1)
					title += L": " + std::wstring(tabPage->szTabKey);

				OverlayPage out;
				out.szTitle = OverlayText(title);

				for (size_t k = 0; k < tabPage->options.size(); k++)
				{
					ModOption* option = tabPage->options[k];
					if (option->szTitle && !wcscmp(option->szTitle, SECTION_TITLE))
						continue;

					out.rows.push_back(ToOverlay(*option));
				}

				pages.push_back(out);
			}
		}

		AcquireSRWLockExclusive(&OverlayLock);
		OverlayCopy.swap(pages);
		ReleaseSRWLockExclusive(&OverlayLock);
	}

	std::vector<OverlayPage> OverlayPages()
	{
		AcquireSRWLockExclusive(&OverlayLock);
		overlayAskedAt = GetTickCount64();

		std::vector<OverlayPage> copy = OverlayCopy;
		ReleaseSRWLockExclusive(&OverlayLock);
		return copy;
	}

	void OverlayPick(const void* id, int32_t choice)
	{
		OverlayChange change = {};
		change.id = id;
		change.value = choice;
		AcquireSRWLockExclusive(&OverlayLock);
		OverlayChanges.push_back(change);
		ReleaseSRWLockExclusive(&OverlayLock);
	}

	void OverlayPress(const void* id)
	{
		OverlayPick(id, -1);
	}

	void Tick()
	{
		TickOverlay();

		static bool isTriedStatic = false;
		if (!isTriedStatic && bInitialized && GameState::IsMainMenuUp())
		{
			isTriedStatic = true;
			EnsureBuilt(nullptr);
		}

		if (!lastChangeTick)
			return;

		if (!askNow && openScreens > 0)
			return;

		if (!askNow && !SettingsScreen::HasRunHook() && GetTickCount64() - lastChangeTick < RESTART_ASK_DELAY)
			return;

		askNow = false;
		lastChangeTick = 0;

		std::vector<int32_t> values = RestartValues();
		if (!NeedsRestart() || values == LastAskedValues)
			return;

		LastAskedValues = values;

		if (!GameMessageBox::IsReady())
		{
			printfInfo("Mod Settings: Restart the game to apply the changes");
			return;
		}

		GameMessageBox::Ask(L"Some changes apply after a restart.\nRestart the game now?", RestartIfYes, HookInfo.szWideName);
	}
}
