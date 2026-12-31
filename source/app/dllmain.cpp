#include "includes.h"
#include "sdk/game/mkutils.h"

#include "sdk/core/LogFile.h"
#include "sdk/core/Features.h"
#include "sdk/core/HookInfo.h"
#include "sdk/core/StateFile.h"
#include "sdk/core/TTHPlugins.h"
#include "sdk/game/mk12.h"
#include "sdk/game/Fight.h"
#include "sdk/mk1hook/sdk.h"
#include "sdk/optional/Announcer.h"
#include "sdk/patch/GamePatchManager.h"
#include "sdk/services/PakMods.h"
#include "sdk/services/MainMenu.h"
#include "sdk/services/GameBuild.h"
#include "sdk/services/GameToast.h"
#include "sdk/services/GameMessageBox.h"
#include "sdk/services/VersionInfo.h"
#include "mk12hook.h"
#include "FloydTower.h"
#include "AppFeatures.h"
#include "AppSettings.h"
#include "ModSettings.h"
#include "StateMigration.h"
#include <string>
#include <tlhelp32.h>
#include <VersionHelpers.h>

constexpr const char* CURRENT_HOOK_VERSION = "1.2.1";

const SdkHookInfo HookInfo = {
	"MK12TTH",														// szName
	L"MK12TTH",														// szWideName
	CURRENT_HOOK_VERSION,											// szVersion
	"TT Hook",														// szPluginTab
	"thethiny's MK1 Mod Console",									// szConsoleTitle
	"@thethiny",													// szMaintainer
	nullptr,														// szStateFile
	nullptr,														// szLogFile
	L"Mods",														// szModRoot
	L"Content/Mods/",												// szModStateKeyPrefix
	L"../../../MK12/Config/Mods/",									// szModConfigInPak
	"string_swaps.txt",												// szStringSwapFile
	L"MK12TTH",														// szTextTable
	L"MK12TTH_",													// szTextKeyPrefix
	L"MK12TTH",														// szSettingsTab
	90,																// settingsTabOrder
	0x7000,															// firstOptionId, far from the game's own ids
	L"MODS",														// szMainMenuEntry, the label is shown as is
	L"Check your active mods and toggle the features in-game",		// szMainMenuDescription
	50,																// mainMenuEntryId, the game doesn't read it
	L"MOD SETTINGS",												// szPauseEntry
	L"MK12TTH",														// szButtonId
	nullptr,														// szRestartScript
};

void CreateConsole();
void SpawnError(const char*);
void PreGameHooks();
void ProcessSettings();
bool OnInitializeHook();

LRESULT CALLBACK KeyboardProc(int code, WPARAM wParam, LPARAM lParam)
{
	bool state = lParam >> 31, transition = lParam & 0x40000000;

	auto RepeatCount = LOWORD(lParam);

	//if (code >= 0 && !state) // State 0 -> Down
	//{
	//	if (!transition) // Transition 0 -> Being Pressed (PosEdge), 1 -> Being Held.
	//	{t
	//		if (wParam == AppSettingsMgr->iVKMenuToggle)
	//		{
	//			// GuiMenu->ToggleActive();
	//		}

	//		if (SettingsMgr->bDebug)
	//		{

	//		}

	//	}
	//}
	return CallNextHookEx(0, code, wParam, lParam);
}

void CreateConsole()
{
	FreeConsole();
	AllocConsole();

	FILE* fNull;
	freopen_s(&fNull, "CONOUT$", "w", stdout);
	freopen_s(&fNull, "CONOUT$", "w", stderr);

	std::string consoleName = HookInfo.szConsoleTitle;
	SetConsoleTitleA(consoleName.c_str());
	HookMetadata::Console = GetStdHandle(STD_OUTPUT_HANDLE);

	DWORD dwMode = 0;
	GetConsoleMode(HookMetadata::Console, &dwMode);
	dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
	SetConsoleMode(HookMetadata::Console, dwMode);

	printfCyan("%s - Maintained by ", HookInfo.szName);
	printfInfo("%s", HookInfo.szMaintainer);
	printfGreen("ESettingsManager::bEnableConsoleWindow = true\n");
}

void PreGameHooks()
{
	GamePatcher->Init(GetModuleHandle(nullptr), CURRENT_HOOK_VERSION);

	if (SettingsMgr->ShouldLog(Log::Verbose))
		printf("Generated Trampolines\n");

	IATable = ProcessPatch::ParseImportTable();

	ModSettings::SetModVersion(CURRENT_HOOK_VERSION);
	Features::RegisterAll();
	Features::HookAll();

	const TTHMenu* menu = nullptr;
	if (Features::IsHooked(AppFeature::ModSettings))
		menu = ModSettings::PluginMenu();

	TTHPlugins::FeatureLookup features = { Features::IsKeyActive, Features::KeyTitle };
	/*TTHPlugins::ContentFolderType* contentHost = nullptr;
	if (Features::IsHooked(Features::Id::PakMods))
		contentHost = PakMods::AddFolder;

	TTHPlugins::LoadAll(menu, &features, contentHost);*/
	TTHPlugins::HostServices host = {};
	if (Features::IsHooked(Features::Id::PakMods))
		host.AddFolder = PakMods::AddFolder;

	// from MOD SETTINGS, show entries on main menu
	if (Features::IsHooked(AppFeature::ModSettings))
		host.AddMainMenuEntry = (TTHPlugins::MainMenuEntryType*)MainMenu::AddPluginEntry;

	TTHPlugins::LoadAll(menu, &features, &host);
	Features::ReadyAll();

	if (Features::IsHooked(AppFeature::ModSettings))
		ModSettings::Init(Features::IsHooked(Features::Id::PakMods));

	Features::PrintSummary();

	CachedPatternsMgr->Flush();
}

void ProcessSettings()
{
	// KeyBinds
	AppSettingsMgr->iVKCheats				= StringToVK(AppSettingsMgr->hkCheats);
	AppSettingsMgr->iVKMenuToggle			= StringToVK(AppSettingsMgr->hkMenu);
	AppSettingsMgr->iVKMenuInfo				= StringToVK(AppSettingsMgr->hkInfo);

	// DLL Procs
	HookMetadata::sLFS.ModLoader			= ParseLibFunc(AppSettingsMgr->szModLoader);
	HookMetadata::sLFS.AntiCheatEngine		= ParseLibFunc(AppSettingsMgr->szAntiCheatEngine);
	HookMetadata::sLFS.CurlSetOpt			= ParseLibFunc(AppSettingsMgr->szCurlSetOpt);
	HookMetadata::sLFS.CurlPerform			= ParseLibFunc(AppSettingsMgr->szCurlPerform);

	printfCyan("Parsed Settings\n");
}

void SpawnError(const char* msg)
{
	MessageBoxA(NULL, msg, HookInfo.szName, MB_ICONEXCLAMATION);
}

bool HandleWindowsVersion()
{
	if (IsWindows10OrGreater())
	{
		return true;
	}

	if (IsWindows7SP1OrGreater())
	{
		SpawnError("ASIMK1 doesn't officially support Windows 8 or 7 SP1. It may misbehave.");
		return true;
	}

	SpawnError("ASIMK1 doesn't support Windows 7 or Earlier. Might not work.");
	return true;
}

bool HandleOldUltimateMK1()
{
	char dllPath[MAX_PATH];
	GetModuleFileNameA(HookMetadata::CurrentDllModule, dllPath, MAX_PATH);

	std::string folder = dllPath;
	folder = folder.substr(0, folder.find_last_of('\\') + 1);
	if (GetFileAttributesA((folder + "UltimateMK1.asi").c_str()) == INVALID_FILE_ATTRIBUTES
	   && GetFileAttributesA((folder + "UltimateMK1.ehp").c_str()) == INVALID_FILE_ATTRIBUTES
	)
		return true;

	SpawnError("Found an older Ultimate MK1. Update it or downgrade MK12TTH.");
	return false;
}

inline bool VerifyProcessName(std::string expected_process)
{
	std::string process_name = GetProcessName();

	for (size_t i = 0; i < process_name.length(); ++i)
	{
		process_name[i] = (char)std::tolower(process_name[i]);
	}

	for (size_t i = 0; i < expected_process.length(); ++i)
	{
		expected_process[i] = (char)std::tolower(expected_process[i]);
	}

	return (process_name == expected_process);
}

bool OnInitializeHook()
{
	StateMigration::Migrate();
	FirstRunMgr->Init();
	SettingsMgr->Init();
	PatternsMgr->Init();
	AppSettingsMgr->Init();

	if (!HandleWindowsVersion())
		return false;

	if (!HandleOldUltimateMK1())
		return false;

	if (!SettingsMgr->bAllowNonMK && !VerifyProcessName("mk12.exe"))
	{
		SpawnError("This dll is made to work only with MK12.exe");
		return false;
	}

	if (SettingsMgr->bEnableConsoleWindow)
	{
		CreateConsole();
	}

	if (AppSettingsMgr->bEnableKeyboardHotkeys)
	{
		if (!(HookMetadata::KeyboardProcHook = SetWindowsHookEx(WH_KEYBOARD, KeyboardProc, HookMetadata::CurrentDllModule, GetCurrentThreadId())))
		{
			char x[100];
			sprintf(x, "Failed To Hook Keyboard FN: 0x%X", GetLastError());
			MessageBox(NULL, x, "Error", MB_ICONERROR);
		}
	}

	if (SettingsMgr->bPauseOnStart)
	{
		printf("Current Log Level -> %d\n", SettingsMgr->iLogLevel);
		char title[128];
		snprintf(title, sizeof(title), "%s - Paused", HookInfo.szName);
		int result = MessageBoxA(0, "Press OK to continue, Cancel to quit.", title, MB_OKCANCEL | MB_ICONINFORMATION);
		if (result == IDCANCEL)
			ExitProcess(0);
	}

	Features::BeginSetup();
	ProcessSettings();

	uint64_t EXEHash = ProcessPatch::HashTextSection();

	CachedPatternsMgr->Init(EXEHash);

	PreGameHooks(); // Blocking Hooks

	return true;
}

// Plugin Stuff

const char* MK12HookPlugin::GetPluginName()
{
	return HookInfo.szName;
}

const char* MK12HookPlugin::GetPluginProject()
{
	return "MK12HOOK";
}

const char* MK12HookPlugin::GetPluginTabName()
{
	return HookInfo.szPluginTab;
}

void MK12HookPlugin::OnInitialize()
{
	if (MK12HOOKSDK::IsOK())
		return;

	printfInfo("Called as an EHP Plugin");
	MK12HOOKSDK::Initialize();
}

void MK12HookPlugin::OnShutdown()
{
	if (HookMetadata::KeyboardProcHook)
	{
		UnhookWindowsHookEx(HookMetadata::KeyboardProcHook);
		HookMetadata::KeyboardProcHook = nullptr;
	}
}

void MK12HookPlugin::OnFrameTick()
{
	// Things like async calls and polling tasks
}

void MK12HookPlugin::OnFightStartup()
{
	Fight::Starting();
}

char* GetVersionedHookName()
{
	static char tabText[512];
	static bool bPrecalc = false;

	if (bPrecalc)
		return tabText;

	std::strcpy(tabText, MK12HookPlugin::GetPluginName());
	std::strcat(tabText, " Version ");
	std::strcat(tabText, CURRENT_HOOK_VERSION);
	bPrecalc = true;
	return tabText;
}

std::string OverlaySafe(std::string text)
{
	for (size_t at = text.find('%'); at != std::string::npos; at = text.find('%', at + 2))
		text.insert(at, 1, '%');

	return text;
}

void DisplayField(const char* label, const std::string& value, char* buffer, size_t size)
{
	strncpy(buffer, value.c_str(), size - 1);
	buffer[size - 1] = 0;
	MK12HOOKSDK::ImGui_InputText(label, buffer, size);
}

void DisplayWCharField(const char* label, const wchar_t* value)
{
	static char buffer[512];

	if (value)
		snprintf(buffer, sizeof(buffer), "%ws", value);
	else
		buffer[0] = '\0';

	MK12HOOKSDK::ImGui_InputText(label, buffer, sizeof(buffer));
}

void MK12HookPlugin::TabFunction()
{
	if (!MK12HOOKSDK::IsOK())
		return;

	static int counter = 0;
	MK12HOOKSDK::ImGui_Text(GetVersionedHookName());

	if (Features::IsHooked(Features::Id::VersionInfo))
	{
		static char versionLabel[256] = {};
		static bool versionResolved = false;

		if (!versionResolved)
		{
			const wchar_t* buildDate = nullptr;
			if (MK12::GetBuildDate)
				buildDate = MK12::GetBuildDate();

			//int changelist = 0;
			//if (MK12::GetChangelist)
			//	changelist = MK12::GetChangelist();
			int changelist = VersionInfo::Changelist();

			const wchar_t* nrsVer = nullptr;

			if (MK12::GetNRSClientVersion)
			{
				MK12UE::FString* ver = MK12::GetNRSClientVersion();
				if (ver && !ver->IsEmpty())
					nrsVer = ver->c_str();
			}

			if (buildDate || changelist || nrsVer)
			{
				snprintf(versionLabel, sizeof(versionLabel), "Game: %ws | %s%ws | CL-%d",
					buildDate ? buildDate : L"",
					nrsVer ? "v" : "",
					nrsVer ? nrsVer : L"",
					changelist);

				if (nrsVer)
					versionResolved = true;
			}
		}

		if (versionLabel[0])
			MK12HOOKSDK::ImGui_Text(versionLabel);
	}

	if (!GameBuild::PakKey().empty())
	{
		static char pakKeyLabel[96] = {};
		if (!pakKeyLabel[0])
			snprintf(pakKeyLabel, sizeof(pakKeyLabel), "Pak Key: %s", GameBuild::PakKey().c_str());

		MK12HOOKSDK::ImGui_Text(pakKeyLabel);
		if (MK12HOOKSDK::ImGui_Button("Copy Pak Key"))
			ModSettings::ToClipboard(std::wstring(GameBuild::PakKey().begin(), GameBuild::PakKey().end()));
	}

	if (MK12HOOKSDK::ImGui_CollapsingHeader("Features"))
	{
		for (int i = 0; i < Features::ShownCount(); i++)
		{
			Features::Id which = Features::ShownAt(i);

			const char* state = "off";	// Matches the default of Features::Explain

			switch (Features::GetState(which))
			{
			case Features::State::Pending:
				state = "not ready";
				break;
			case Features::State::Hooked:
				state = "off";
				if (Features::IsActive(which))
					state = "on";

				break;
			case Features::State::Disabled:
				state = "setting turned off, requires a restart after toggle";
				break;
			case Features::State::Failed:
				state = "pattern failed to be found or patch did not land";
				break;
			case Features::State::Blocked:
				state = "needs another feature which is not active";
				break;
			default:
				break;
			}
			char line[192];
			snprintf(line, sizeof(line), "%ls: %s", Features::Get(which)->szTitle, state);
			MK12HOOKSDK::ImGui_Text(line);
		}
	}

	if (ModSettings::IsAvailable())
	{
		std::vector<ModSettings::OverlayPage> pages = ModSettings::OverlayPages();

		for (size_t i = 0; i < pages.size(); i++)
		{
			const ModSettings::OverlayPage& overlayPage = pages[i];
			if (!MK12HOOKSDK::ImGui_CollapsingHeader(overlayPage.szTitle.c_str()))
				continue;

			for (size_t j = 0; j < overlayPage.rows.size(); j++)
			{
				const ModSettings::OverlayRow& row = overlayPage.rows[j];

				char label[256];
				snprintf(label, sizeof(label), "%s##%p", row.szTitle.c_str(), row.id);

				if (row.isCategory)
				{
					MK12HOOKSDK::ImGui_Separator();
					MK12HOOKSDK::ImGui_Text(OverlaySafe(row.szTitle).c_str());
				}
				else if (row.isAction)
				{
					if (MK12HOOKSDK::ImGui_Button(label))
						ModSettings::OverlayPress(row.id);
				}
				else if (!row.choices.empty())
				{
					const char* shown = "";
					if (row.picked >= 0 && row.picked < (int)row.choices.size())
						shown = row.choices[row.picked].c_str();

					if (MK12HOOKSDK::ImGui_BeginCombo(label, shown))
					{
						for (int k = 0; k < (int)row.choices.size(); k++)
						{
							char item[160];
							snprintf(item, sizeof(item), "%s##%d", row.choices[k].c_str(), k);
							if (MK12HOOKSDK::ImGui_Selectable(item, k == row.picked) && k != row.picked)
								ModSettings::OverlayPick(row.id, k);

							if (k == row.picked)
								MK12HOOKSDK::ImGui_SetItemDefaultFocus();
						}

						MK12HOOKSDK::ImGui_EndCombo();
					}
				}
				else
				{
					std::string line = row.szTitle + ": " + row.szValue;
					MK12HOOKSDK::ImGui_Text(OverlaySafe(line).c_str());

					size_t rest = std::string::npos;
					if (!row.szValue.empty())
						rest = row.szText.find("\n\n");

					if (rest != std::string::npos)
						MK12HOOKSDK::ImGui_Text(OverlaySafe("    " + row.szText.substr(rest + 2)).c_str());
				}
			}
		}
	}

	if (Features::IsHooked(Features::Id::NameTable))
	{
		if (MK12HOOKSDK::ImGui_CollapsingHeader("UE4"))
		{
			MK12HOOKSDK::ImGui_Text("UNameTable");

			bool bIsNameInit = MK12::UMainNameTable->IsInitialized;

			int iNameTablesCount = MK12::UNameTable->TablesCount;

			int iNameTablesSize = MK12::UNameTable->ProbTablesSize;

			MK12HOOKSDK::ImGui_Checkbox("Is UName Initialized", &bIsNameInit);
			MK12HOOKSDK::ImGui_InputInt("UName Tables Count", &iNameTablesCount);
			MK12HOOKSDK::ImGui_InputInt("UName Tables Size", &iNameTablesSize);
		}
	}
	else
	{
		MK12HOOKSDK::ImGui_Text("UName Object Not Patched - UName Info Disabled");
	}

	if (MK12HOOKSDK::ImGui_CollapsingHeader("Network"))
	{
		if (Features::IsHooked(Features::Id::PrivateServer))
		{
			char buffer[512];
			if (HookMetadata::eServerProxyMode == HookMetadata::PROXY_GAME_OFFLINE)
				snprintf(buffer, sizeof(buffer), "Server Proxy: %s (Config) [offline]", SettingsMgr->szServerUrl.c_str());
			else
				snprintf(buffer, sizeof(buffer), "Server Proxy: %s (Config)", SettingsMgr->szServerUrl.c_str());
			MK12HOOKSDK::ImGui_Text(buffer);
		}
		else
		{
			MK12HOOKSDK::ImGui_Text("Server Proxy: Disabled");
		}

		if (Features::IsHooked(Features::Id::Curl))
		{
			MK12HOOKSDK::ImGui_Separator();

			bool bRedirect = HookMetadata::ActiveModsMap["bCurlRedirect"];

			bool bRequestCapture = HookMetadata::ActiveModsMap["bCurlRequestCapture"];

			bool bResponseCapture = HookMetadata::ActiveModsMap["bCurlResponseCapture"];

			MK12HOOKSDK::ImGui_Checkbox("URL Redirect", &bRedirect);
			MK12HOOKSDK::ImGui_Checkbox("Request Capture", &bRequestCapture);
			MK12HOOKSDK::ImGui_Checkbox("Response Capture", &bResponseCapture);
		}
	}

	if (Features::IsHooked(Features::Id::ProfileGetter))
	{
		if (MK12HOOKSDK::ImGui_CollapsingHeader("Profile Information"))
		{
			DisplayWCharField("Platform", HookMetadata::UserProfileInfo.Platform);
			DisplayWCharField("PlatformId", HookMetadata::UserProfileInfo.PlatformId);
			DisplayWCharField("SaveKey", HookMetadata::UserProfileInfo.SaveKey);

			if (Features::IsHooked(Features::Id::ProfileGetter) || Features::IsHooked(AppFeature::FloydTracking))
			{
				DisplayWCharField("HydraId", HookMetadata::UserProfileInfo.HydraId);
				DisplayWCharField("WBId", HookMetadata::UserProfileInfo.WBId);
			}
			else
			{
				MK12HOOKSDK::ImGui_Text("HydraId and WBId need Profile Getter or Floyd Tracking");
				// TODO: Update the Mod Registry to give off ImGui strings, something like GetStateForGUI()
			}

			// Available only when user is online
			MK12HOOKSDK::ImGui_Separator();
			static char platformBuffer[16];
			static char ticketBuffer[2048];
			static char tokenBuffer[2048];

			DisplayField("Auth Platform", HookMetadata::sUserKeys.szPlatform, platformBuffer, sizeof(platformBuffer));
			DisplayField("Auth Ticket", HookMetadata::sUserKeys.szPlatformTicket, ticketBuffer, sizeof(ticketBuffer));
			DisplayField("Access Token", HookMetadata::sUserKeys.szAccessToken, tokenBuffer, sizeof(tokenBuffer));
		}
	}
	else
	{
		MK12HOOKSDK::ImGui_Text("Profile Info Extraction is not enabled");
	}

	if (Features::IsHooked(Features::Id::Popups))
	{
		if (MK12HOOKSDK::ImGui_CollapsingHeader("Game Message Box"))
		{
			static char message[512] = "";
			static bool bPausesGame = false;

			static GameMessageBox::Handle lastNotice = GameMessageBox::NoHandle;
			MK12HOOKSDK::ImGui_InputText("Message", message, sizeof(message));
			MK12HOOKSDK::ImGui_Checkbox("Pauses Game", &bPausesGame);

			if (MK12HOOKSDK::ImGui_Button("Show Message Box") && message[0])
				GameMessageBox::Confirm(GameMessageBox::MessageText::Plain(message), nullptr, HookInfo.szWideName, bPausesGame);

			if (MK12HOOKSDK::ImGui_Button("Show Notice") && message[0])
			{
				GameMessageBox::Dismiss(lastNotice);
				lastNotice = GameMessageBox::Notice(GameMessageBox::MessageText::Plain(message), HookInfo.szWideName, bPausesGame);
			}

			if (MK12HOOKSDK::ImGui_Button("Show Toast") && message[0])
				GameToast::Show(HookInfo.szWideName, GameMessageBox::MessageText::Plain(message));

			if (MK12HOOKSDK::ImGui_Button("Dismiss Notice"))
			{
				GameMessageBox::Dismiss(lastNotice);
				lastNotice = GameMessageBox::NoHandle;
			}

			MK12HOOKSDK::ImGui_Text("Waits for loading screens and online modes to end");
		}
	}
	else
	{
		MK12HOOKSDK::ImGui_Text("Game Message Box is not enabled");
	}

	/*if (MK12HOOKSDK::ImGui_CollapsingHeader("Input"))
	{
		MK12HOOKSDK::ImGui_InputInt("InputInt", &counter);


		static float flt = 1.0f;

		MK12HOOKSDK::ImGui_InputFloat("InputFloat", &flt);

		MK12HOOKSDK::ImGui_Separator();

		static char comboBuffer[256] = {};

		MK12HOOKSDK::ImGui_InputText("InputText", comboBuffer, sizeof(comboBuffer));

		static const char* comboContent[3] = {
			"One",
			"Two",
			"Three",
		};

		if (MK12HOOKSDK::ImGui_BeginCombo("Combo", comboBuffer))
		{
			for (int n = 0; n < 3; n++)
			{
				bool is_selected = (comboBuffer == comboContent[n]);
				if (MK12HOOKSDK::ImGui_Selectable(comboContent[n], is_selected))
					sprintf_s(comboBuffer, comboContent[n]);

				if (is_selected)
					MK12HOOKSDK::ImGui_SetItemDefaultFocus();

			}

			MK12HOOKSDK::ImGui_EndCombo();
		}
	}

	if (MK12HOOKSDK::ImGui_CollapsingHeader("Color"))
	{
		static float color[4] = {};
		MK12HOOKSDK::ImGui_ColorEdit4("RGB pick", color);
	}*/
}

// Dll Entry

bool APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpRes)
{
	HookMetadata::CurrentDllModule = hModule;

	switch (reason)
	{
	case DLL_PROCESS_ATTACH:
		//MK12HookPlugin::OnInitialize(hModule);
		LogFile::Start();
		printfInfo("Initializing %s", HookInfo.szName);
		OnInitializeHook();
		break;
	case DLL_THREAD_ATTACH:
		break;
	case DLL_THREAD_DETACH:
		break;
	case DLL_PROCESS_DETACH:
		MK12HookPlugin::OnShutdown();
		break;
	}
	return true;
}