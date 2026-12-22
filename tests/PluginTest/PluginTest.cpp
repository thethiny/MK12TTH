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

void Prepare()
{
	const char* files[] = { "aardvark", "alpha", "beta", "custom", "delta", "epsilon", "eta", "gamma", "loopa", "loopb",
		"spaced", "theta", "twin", "unregistered", "zeta" };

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

void CheckStates()
{
	printf("States\n");
	Check(Ends("alpha", TTHPlugins::State::Started, ""), "alpha");
	Check(Ends("beta", TTHPlugins::State::Started, ""), "beta");
	Check(Ends("aardvark", TTHPlugins::State::Started, ""), "aardvark");
	Check(Ends("custom", TTHPlugins::State::Started, ""), "custom");
	Check(Ends("spaced", TTHPlugins::State::Started, ""), "spaced");
	Check(Ends("delta", TTHPlugins::State::Failed, "Test failure"), "delta");
	Check(Ends("epsilon", TTHPlugins::State::Skipped, "Needs delta (not started)"), "epsilon");
	Check(Ends("eta", TTHPlugins::State::Skipped, "Needs zeta (off)"), "eta");
	Check(Ends("gamma", TTHPlugins::State::Skipped, "Needs Alpha 1.10 or newer"), "gamma");
	Check(Ends("theta", TTHPlugins::State::Skipped, "Needs missing (not installed)"), "theta");
	Check(Ends("loopa", TTHPlugins::State::Skipped, "Its plugins need each other"), "loopa");
	Check(Ends("loopb", TTHPlugins::State::Skipped, "Its plugins need each other"), "loopb");
	Check(Ends("zeta", TTHPlugins::State::Off, ""), "zeta");
	Check(Ends("twin", TTHPlugins::State::Failed, "It has the same id as alpha.ttp"), "twin");
	Check(Ends("unregistered", TTHPlugins::State::Failed, "Couldn't register"), "unregistered");
	Check(Ends("notdll", TTHPlugins::State::Failed, "Couldn't be loaded"), "notdll");
}

void CheckIds()
{
	printf("Ids\n");
	Check(Find("alpha") && Find("alpha")->szId == "alpha", "alpha id");
	Check(Find("spaced") && Find("spaced")->szId == "two_words", "spaced id");
	Check(Find("custom") && Find("custom")->szId == "my_custom", "custom id");
	Check(Find("zeta") && !Find("zeta")->hModule, "zeta unloaded");
}

typedef int32_t (TestMarkerType)();

int32_t Marker(const char* file)
{
	const TTHPlugins::Plugin* plugin = Find(file);
	if (!plugin || !plugin->hModule)
		return -1;

	TestMarkerType* marker = (TestMarkerType*)GetProcAddress(plugin->hModule, "TestMarker");
	if (!marker)
		return -1;

	return marker();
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
	Check(Marker("alpha") == 7, "alpha patch");
	Check(Marker("delta") == 0, "delta patch undone");
	Check(Handles("alpha"), "alpha handler");
	Check(!Handles("beta"), "beta handler removed");
	Check(!Handles("delta"), "delta handler removed");

	char stranger[16] = {};
	GetEnvironmentVariableA("TTH_TEST_STRANGER", stranger, sizeof(stranger));
	Check(!strcmp(stranger, "refused"), "stranger refused");
}

void CheckOrder()
{
	char order[512] = {};
	GetEnvironmentVariableA("TTH_TEST_ORDER", order, sizeof(order));

	printf("Order\n  %s\n", order);
	Check(!strcmp(order, "alpha,beta,custom,spaced,aardvark"), "start order");
}

int main()
{
	printf("PluginTest\n");
	Prepare();
	SetEnvironmentVariableA("TTH_TEST_ORDER", "");

	TTHPlugins::LoadAll(nullptr);
	Check(TTHPlugins::Count() == 16, "16 plugins");
	Check(TTHPlugins::Get(0) && TTHPlugins::Get(0)->szFile == "aardvark.ttp", "aardvark first");
	Check(!TTHPlugins::Get(16), "17th plugin");

	CheckStates();
	CheckIds();
	CheckHost();
	CheckOrder();

	if (failures)
		printf("FAILED: %d failed\n", failures);
	else
		printf("PASSED: 0 failed\n");

	return failures;
}
