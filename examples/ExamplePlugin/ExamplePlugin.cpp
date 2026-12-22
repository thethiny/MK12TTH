#define TTH_PLUGIN
#include "sdk/core/TTHSDK.h"
#include <Windows.h>
#include <string>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

constexpr const char* INI_FILE = "TTHPlugins\\example_plugin.ini";

const MK12TTH::SDK* Host = nullptr;
TTHPluginNeed Needs[1] = {};
TTHMenuChoice Words[2] = {};
TTHMenuChoice Styles[2] = {};

bool bGreeting = true;
std::string szWord;
int32_t style = 0;
int hellos = 0;
int frames = 0;
int fights = 0;
wchar_t hellosText[16] = {};
wchar_t framesText[16] = {};
wchar_t fightsText[16] = {};

void OnFrame(void* context)
{
	frames++;
}

void OnFightStart(void* context)
{
	fights++;
}

void SayHello()
{
	hellos++;

	if (!bGreeting)
		return;

	std::string text = szWord + " from Example Plugin, " + std::to_string(hellos) + " so far";
	if (style == 1)
	{
		for (size_t i = 0; i < text.size(); i++)
			text[i] = (char)toupper((unsigned char)text[i]);

		text += "!";
	}

	Host->Log(text.c_str());
}

int32_t GetStyle()
{
	return style;
}

void SetStyle(int32_t value)
{
	style = value;
}

const wchar_t* HellosText()
{
	swprintf(hellosText, 16, L"%d", hellos);
	return hellosText;
}

const wchar_t* FramesText()
{
	swprintf(framesText, 16, L"%d", frames);
	return framesText;
}

const wchar_t* FightsText()
{
	swprintf(fightsText, 16, L"%d", fights);
	return fightsText;
}

void ReadSettings()
{
	char path[MAX_PATH] = {};
	GetModuleFileNameA((HINSTANCE)&__ImageBase, path, MAX_PATH);

	std::string ini = path;
	ini = ini.substr(0, ini.find_last_of('\\') + 1) + "example_plugin.ini";

	char word[32] = {};
	GetPrivateProfileStringA("Settings", "szWord", "Hello", word, sizeof(word), ini.c_str());
	szWord = word;
}

void AddMenus()
{
	const TTHMenu* menu = Host->Menu;

	Styles[0].szLabel = L"PLAIN";
	Styles[1].szLabel = L"LOUD";
	Styles[1].szDescription = L"Shouts it.";

	void* modsTab = menu->AddModsTab(L"EXAMPLE");
	void* livePage = menu->AddPage(modsTab, L"LIVE", L"Example Plugin's switches. Changes apply right away.");
	menu->AddFlag(livePage, L"GREETING", L"Says hello when you press SAY HELLO.", &bGreeting);
	menu->AddChoice(livePage, L"GREETING STYLE", L"How SAY HELLO says it.", Styles, 2, GetStyle, SetStyle);
	menu->AddAction(livePage, L"SAY HELLO", L"Writes a hello to the console.", SayHello);

	void* aboutPage = menu->AddPage(modsTab, L"ABOUT", L"An example of what a TTH plugin can add.");
	menu->AddCategory(aboutPage, L"EXAMPLE PLUGIN 1.0.0");
	menu->AddInfo(aboutPage, L"HELLOS SAID", L"How many times you pressed SAY HELLO this session.", HellosText);
	menu->AddInfo(aboutPage, L"FRAMES SEEN", L"Game frames since the plugin started.", FramesText);
	menu->AddInfo(aboutPage, L"FIGHTS STARTED", L"Fights started since the plugin started.", FightsText);

	Words[0].szLabel = L"HELLO";
	Words[0].szIniValue = "Hello";
	Words[1].szLabel = L"HI";
	Words[1].szIniValue = "Hi";
	Words[1].szDescription = L"A shorter hello.";

	void* settingsTab = menu->AddSettingsTab(L"EXAMPLE");
	void* settingsPage = menu->AddPage(settingsTab, L"GENERAL", L"Settings for Example Plugin, saved to TTHPlugins\\example_plugin.ini.");
	menu->AddSetting(settingsPage, L"GREETING WORD", L"The word SAY HELLO starts with. Applies after a restart.", INI_FILE, "Settings",
		"szWord", Words, 2, 0);
}

bool Start(const char** failure)
{
	if (!Host)
	{
		*failure = "MK12TTH didn't register it";
		return false;
	}

	ReadSettings();

	if (!Host->Events->Add(Host->szPluginId, TTHEvent::FrameTick, (void*)OnFrame, nullptr, 1000))
	{
		*failure = "Couldn't follow the game's frames";
		return false;
	}

	Host->Events->Add(Host->szPluginId, TTHEvent::FightStart, (void*)OnFightStart, nullptr, 1000);

	if (Host->Menu)
		AddMenus();

	return true;
}

extern "C" __declspec(dllexport) bool TTHRegister(const MK12TTH::SDK* sdk, TTHPluginInfo* info)
{
	Host = sdk;

	Needs[0].szId = "example_base";
	Needs[0].szMinVersion = "1.0";

	info->szId = "example_plugin";
	info->szName = "Example Plugin";
	info->szVersion = "1.0.0";
	info->szAuthor = "thethiny";
	info->needs = Needs;
	info->needCount = 1;
	info->start = Start;
	return true;
}
