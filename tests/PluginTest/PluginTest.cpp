#include "sdk/core/Events.h"
#include "sdk/core/HookInfo.h"
#include "sdk/core/IniReader.h"
#include "sdk/core/StateFile.h"
#include "sdk/core/TTHPlugins.h"
#include <Windows.h>
#include <cstdio>
#include <string>
#include <cstring>

const SdkHookInfo HookInfo = { "PluginTest", L"PluginTest", "test" };

int failures = 0;

#pragma optimize("", off)
extern "C" __declspec(dllexport) __declspec(noinline) int32_t SharedTarget(int32_t x)
{
	return x + 5;
}

extern "C" __declspec(dllexport) __declspec(noinline) int32_t SharedOther(int32_t x)
{
	return x + 6;
}
#pragma optimize("", on)

extern "C" __declspec(dllexport) volatile int32_t SharedValue = 0;

void Check(bool ok, const char* what)
{
	if (ok)
		printf("  OK   %s\n", what);
	else
	{
		printf("  FAIL %s\n", what);
		failures++;
	}
}

std::string ExeFolder()
{
	char path[MAX_PATH] = {};
	GetModuleFileNameA(nullptr, path, MAX_PATH);

	std::string folder = path;
	return folder.substr(0, folder.find_last_of('\\') + 1);
}

// Stands in for Features: Private Server on, Mod Loader off, nothing else exists
bool FeatureOn(const char* key)
{
	return !_stricmp(key, ModId::PRIVATE_SERVER);
}

const wchar_t* FeatureTitle(const char* key)
{
	if (!_stricmp(key, ModId::PRIVATE_SERVER))
		return L"PRIVATE SERVER";

	if (!_stricmp(key, ModId::MOD_LOADER))
		return L"MOD LOADER";

	return nullptr;
}

void Prepare()
{
	const char* files[] = { "aardvark", "alpha", "beta", "custom", "delta", "epsilon", "eta", "gamma", "loopa", "loopb",
		"spaced", "theta", "twin", "unregistered", "zeta", "twinnew", "loopc", "optfail", "optmissing", "featon", "featoff",
		"featopt", "featnone", "oldsdk", "packbase", "packlisten", "packlate", "packdupe", "packfail", "packorphan", "rival" };

	std::string folder = ExeFolder();
	std::string plugins = folder + "TTHPlugins\\";
	CreateDirectoryA(plugins.c_str(), nullptr);

	for (int i = 0; i < sizeof(files) / sizeof(files[0]); i++)
		CopyFileA((folder + "TestPlugin.ttp").c_str(), (plugins + files[i] + ".ttp").c_str(), FALSE);

	HANDLE hFile = CreateFileA((plugins + "notdll.ttp").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);

	DWORD written = 0;
	WriteFile(hFile, "text", 4, &written, nullptr);
	CloseHandle(hFile);

	CIniReader stateIni((char*)StateFile::FileName());
	stateIni.WriteBoolean((char*)StateFile::PLUGINS, (char*)"zeta", false);
	stateIni.WriteBoolean((char*)StateFile::PLUGINS, (char*)"alpha", true);
}

const TTHPlugins::Plugin* Find(const char* file)
{
	std::string name = std::string(file) + ".ttp";
	for (int i = 0; i < TTHPlugins::Count(); i++)
	{
		if (TTHPlugins::Get(i)->szFile == name)
			return TTHPlugins::Get(i);
	}

	return nullptr;
}

bool Ends(const char* file, TTHPlugins::State state, const char* reason)
{
	const TTHPlugins::Plugin* plugin = Find(file);
	return plugin && plugin->current == state && plugin->szReason == reason;
}

bool Has(const std::vector<std::string>& lines, const char* line)
{
	for (size_t i = 0; i < lines.size(); i++)
	{
		if (lines[i] == line)
			return true;
	}

	return false;
}

bool HasNote(const char* file, const char* note)
{
	const TTHPlugins::Plugin* plugin = Find(file);
	return plugin && Has(plugin->notes, note);
}

bool HasConflict(const char* file, const char* line)
{
	const TTHPlugins::Plugin* plugin = Find(file);
	return plugin && Has(TTHPlugins::Conflicts(plugin), line);
}

std::vector<std::wstring> ContentPaths;
std::vector<std::wstring> ContentNames;

bool AddContent(const wchar_t* path, const wchar_t* name)
{
	ContentPaths.push_back(path);
	ContentNames.push_back(name);
	return true;
}

std::vector<std::wstring> EntryTitles;
std::vector<TTHActionType*> EntryActions;

bool AddEntry(const char* plugin, const wchar_t* title, const wchar_t* description, TTHActionType* onPick)
{
	EntryTitles.push_back(std::wstring(title) + L" (" + std::wstring(plugin, plugin + strlen(plugin)) + L")");
	EntryActions.push_back(onPick);
	return true;
}

bool EndsWith(const std::wstring& text, const std::wstring& end)
{
	return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

bool EnvIs(const char* name, const char* value)
{
	char text[512] = {};
	GetEnvironmentVariableA(name, text, sizeof(text));
	return !strcmp(text, value);
}

void CheckStates()
{
	printf("States\n");
	Check(Ends("alpha", TTHPlugins::State::Started, ""), "alpha");
	Check(Ends("beta", TTHPlugins::State::Started, ""), "beta");
	Check(Ends("aardvark", TTHPlugins::State::Started, ""), "aardvark");
	Check(Ends("custom", TTHPlugins::State::Started, ""), "custom");
	Check(Ends("spaced", TTHPlugins::State::Started, ""), "spaced");
	Check(Ends("delta", TTHPlugins::State::Failed, "Test failure"), "delta");
	Check(Ends("epsilon", TTHPlugins::State::Skipped, "Needs delta (failed)"), "epsilon");
	Check(Ends("eta", TTHPlugins::State::Skipped, "Needs zeta (off)"), "eta");
	Check(Ends("gamma", TTHPlugins::State::Skipped, "Needs Alpha 1.10 or newer (too old)"), "gamma");
	Check(Ends("theta", TTHPlugins::State::Skipped, "Needs missing (not installed)"), "theta");
	Check(Ends("zeta", TTHPlugins::State::Off, ""), "zeta");
	Check(Ends("unregistered", TTHPlugins::State::Failed, "Couldn't register"), "unregistered");
	Check(Ends("notdll", TTHPlugins::State::Failed, "Couldn't be loaded"), "notdll");
}

void CheckDuplicates()
{
	printf("Duplicates\n");
	Check(Ends("twin", TTHPlugins::State::Duplicate, "Alpha is already loaded from alpha.ttp (duplicate skipped)"), "same version skipped");
	Check(Ends("twinnew", TTHPlugins::State::DuplicateMismatch, "Alpha 1.2 is already loaded from alpha.ttp; this copy is 1.3"), "other version failed");
	Check(Ends("packdupe", TTHPlugins::State::Duplicate, "packbase is already loaded from pack (duplicate skipped)"), "package copy skipped");
	Check(Find("twin") && !Find("twin")->hModule && Find("twinnew") && !Find("twinnew")->hModule, "copies unloaded");
	Check(Find("twin") && Find("twin")->Original == Find("alpha"), "copy points at the loaded one");
	Check(!TTHPlugins::HasSwitch(Find("twin")) && !TTHPlugins::HasSwitch(Find("twinnew")), "copies have no switch");
	Check(TTHPlugins::HasSwitch(Find("alpha")) && TTHPlugins::HasSwitch(Find("zeta")), "loaded and off plugins have a switch");
	Check(!TTHPlugins::HasSwitch(Find("notdll")), "unreadable plugin has no switch");
}

void CheckLoops()
{
	printf("Loops\n");
	Check(Ends("loopa", TTHPlugins::State::Failed, "loopa and loopb need each other"), "loopa");
	Check(Ends("loopb", TTHPlugins::State::Failed, "loopa and loopb need each other"), "loopb");
	Check(Ends("loopc", TTHPlugins::State::Skipped, "Needs loopa (failed)"), "loopc needs a looped plugin");
}

void CheckNeeds()
{
	printf("Needs\n");
	Check(Ends("optfail", TTHPlugins::State::Started, ""), "optional need failed, still started");
	Check(HasNote("optfail", "Runs without delta (failed)"), "optfail told");
	Check(Ends("optmissing", TTHPlugins::State::Started, ""), "optional need missing, still started");
	Check(HasNote("optmissing", "Runs without missing (not installed)"), "optmissing told");
	Check(EnvIs("TTH_TEST_HAS", "ok"), "Has answers plugins and features");
	Check(EnvIs("TTH_TEST_CONTENT", "ok"), "content folders only under the plugin's own folder");
	Check(EnvIs("TTH_TEST_MAINMENU", "ok"), "main menu entries for started plugins only");
	Check(EntryTitles.size() == 1 && EntryTitles[0] == L"BETA MODE (beta)", "main menu entry carries its plugin");
	if (!EntryActions.empty())
		EntryActions[0]();
	Check(EnvIs("TTH_TEST_PICKED", "beta"), "picking the entry runs the plugin's code");
	Check(ContentNames.size() == 2 && ContentNames[0] == L"TTHPlugins\\alpha\\Content" && ContentNames[1] == L"TTHPlugins\\alpha\\Skins", "content folder names");
	Check(ContentPaths.size() == 2 && EndsWith(ContentPaths[0], L"\\TTHPlugins\\alpha\\Content"), "content folder path");
	Check(Ends("featon", TTHPlugins::State::Started, ""), "feature need on");
	Check(Ends("featoff", TTHPlugins::State::Skipped, "Needs MOD LOADER (off in PluginTest)"), "feature need off, shown by title");
	Check(Ends("featopt", TTHPlugins::State::Started, ""), "optional feature need off, still started");
	Check(HasNote("featopt", "Runs without MOD LOADER (off in PluginTest)"), "featopt told");
	Check(Ends("featnone", TTHPlugins::State::Skipped, "Needs bNoSuchFeature (not in PluginTest)"), "unknown feature");
	Check(TTHPlugins::NeedText(Find("optfail"), 0) == "delta, optional (failed)", "need text");
	Check(TTHPlugins::NeedText(Find("beta"), 0) == "Alpha 1.0 or newer (ready)", "need text ready");
	Check(TTHPlugins::NeedText(Find("featoff"), 0) == "MOD LOADER (off in PluginTest)", "need text feature");
	Check(TTHPlugins::NeedText(Find("featon"), 0) == "PRIVATE SERVER (ready)", "need text feature ready");
	Check(TTHPlugins::GetNeedState(Find("featoff"), 0) == TTHPlugins::NeedState::FeatureOff, "need state feature off");
	Check(TTHPlugins::GetNeedState(Find("beta"), 0) == TTHPlugins::NeedState::Ready, "need state ready");
	Check(TTHPlugins::GetNeedState(Find("gamma"), 0) == TTHPlugins::NeedState::TooOld, "need state too old");
}

void CheckOldSdk()
{
	printf("Old SDK\n");
	const TTHPlugins::Plugin* plugin = Find("oldsdk");
	Check(plugin && plugin->sdkVersion == 1, "reports SDK 1");
	Check(Ends("oldsdk", TTHPlugins::State::Started, ""), "started");
	Check(plugin && plugin->needs.size() == 2 && !strcmp(plugin->needs[1].szId, "my_custom"), "needs read in the old layout");
}

void CheckIds()
{
	printf("Ids\n");
	Check(Find("alpha") && Find("alpha")->szId == "alpha", "alpha id");
	Check(Find("spaced") && Find("spaced")->szId == "two_words", "spaced id");
	Check(Find("custom") && Find("custom")->szId == "my_custom", "custom id");
	Check(Find("zeta") && !Find("zeta")->hModule, "zeta unloaded");
	Check(Find("packlisten") && Find("packlisten")->szPackage == "pack", "package read");
	Check(TTHPlugins::DisplayName(Find("alpha")) == "Alpha", "display name");
	Check(TTHPlugins::DisplayName(Find("notdll")) == "notdll.ttp", "display name falls back to the file");
}

typedef int32_t (TestExportType)();

int32_t CallExport(const char* file, const char* name)
{
	const TTHPlugins::Plugin* plugin = Find(file);
	if (!plugin || !plugin->hModule)
		return -1;

	TestExportType* exported = (TestExportType*)GetProcAddress(plugin->hModule, name);
	if (!exported)
		return -1;

	return exported();
}

bool Handles(const char* module)
{
	const SdkHandlerList* handlers = Events::List(Events::Id::FrameTick);
	for (int32_t i = 0; i < handlers->count; i++)
	{
		if (!strcmp(handlers->items[i].szModule, module))
			return true;
	}

	return false;
}

void CheckHost()
{
	printf("Host\n");
	Check(CallExport("alpha", "TestMarker") == 7, "alpha patch");
	Check(CallExport("delta", "TestMarker") == 0, "delta patch undone");
	Check(Handles("alpha"), "alpha handler");
	Check(!Handles("beta"), "beta handler removed");
	Check(!Handles("delta"), "delta handler removed");
	Check(EnvIs("TTH_TEST_STRANGER", "refused"), "stranger refused");
}

void CheckPackages()
{
	printf("Packages\n");
	std::vector<std::string> packages = TTHPlugins::Packages();
	Check(packages.size() == 2 && packages[0] == "pack" && packages[1] == "other", "packages listed once, in file order");
	Check(EnvIs("TTH_TEST_SHARED_WRITE", "written"), "same package rewrites the same spot (GamePatcher allows it)");
	Check(EnvIs("TTH_TEST_PARTIAL", "refused"), "same package overlapping write refused");
	Check(EnvIs("TTH_TEST_SECOND_HOOK", "refused"), "second hook in the same package refused");
	Check(EnvIs("TTH_TEST_SECOND_PLACE", "refused"), "same hook id placed twice refused");
	Check(SharedValue == 3, "other package rewrite landed");
	Check(HasConflict("rival", "Its RivalValue conflicts with packbase's PackValue"), "other package write is a conflict");
	Check(HasConflict("rival", "Its RivalHook conflicts with packbase's SharedHook"), "other package hook is a conflict");
	Check(TTHPlugins::Conflicts(Find("rival")).size() == 2, "rival shows 2 conflicts");
	Check(HasConflict("packbase", "Its PackValue conflicts with rival's RivalValue"), "packbase shows the write conflict");
	Check(TTHPlugins::Conflicts(Find("packbase")).size() == 2, "packbase shows 2 conflicts");
	Check(TTHPlugins::Conflicts(Find("packlisten")).empty(), "packlisten shows none");
	Check(TTHPlugins::Conflicts(Find("packlate")).empty(), "packlate shows none");
	Check(Ends("rival", TTHPlugins::State::Started, ""), "rival still started");
}

void CheckListeners()
{
	printf("Listeners\n");
	Check(SharedTarget(0) == 521, "listeners called in load order");
	Check(Ends("packorphan", TTHPlugins::State::Started, ""), "packorphan started");
	Check(HasNote("packorphan", "Runs without packfail (failed)"), "packorphan told");
	Check(HasNote("packorphan", "packfail removed FailHook (failed)"), "listener on a failed hook told");
	Check(EnvIs("TTH_TEST_ORPHAN", "refused"), "listen on a failed hook refused");
	Check(SharedOther(0) == 6, "failed hook undone");

	Check(CallExport("packbase", "TestUndo") > 0, "hook owner undoes");
	Check(SharedTarget(0) == 5, "hook gone");
	Check(SharedValue == 0, "shared write undone with its first owner");
	Check(HasNote("packlisten", "packbase removed SharedHook"), "packlisten told");
	Check(HasNote("packlate", "packbase removed SharedHook"), "packlate told");
}

void CheckOrder()
{
	char order[512] = {};
	GetEnvironmentVariableA("TTH_TEST_ORDER", order, sizeof(order));

	// Ready plugins with a package or needs start first, plain ones after in file order; alpha starts early because beta needs it
	printf("Order\n  %s\n", order);
	Check(!strcmp(order, "featon,featopt,optmissing,packbase,packlate,packlisten,packorphan,rival,alpha,beta,aardvark,custom,oldsdk,optfail,spaced"),
		"start order");
}

int main()
{
	printf("PluginTest\n");
	Prepare();
	SetEnvironmentVariableA("TTH_TEST_ORDER", "");

	TTHPlugins::FeatureLookup features = { FeatureOn, FeatureTitle };
	SetEnvironmentVariableA("TTH_TEST_CONTENT", "");
	SetEnvironmentVariableA("TTH_TEST_MAINMENU", "");
	SetEnvironmentVariableA("TTH_TEST_PICKED", "");
	TTHPlugins::HostServices host = {};
	host.AddFolder = AddContent;
	host.AddMainMenuEntry = AddEntry;
	TTHPlugins::LoadAll(nullptr, &features, &host);
	Check(TTHPlugins::Count() == 32, "32 plugins");
	Check(TTHPlugins::Get(0) && TTHPlugins::Get(0)->szFile == "aardvark.ttp", "aardvark first");
	Check(!TTHPlugins::Get(32), "33rd plugin");

	CheckStates();
	CheckDuplicates();
	CheckLoops();
	CheckNeeds();
	CheckOldSdk();
	CheckIds();
	CheckHost();
	CheckPackages();
	CheckListeners();
	CheckOrder();

	if (failures)
		printf("FAILED: %d failed\n", failures);
	else
		printf("PASSED: 0 failed\n");

	return failures;
}
