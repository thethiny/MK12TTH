#define TTH_PLUGIN
#include "sdk/core/TTHSDK.h"
#include <Windows.h>
#include <string>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

std::string fileName;
const MK12TTH::SDK* Host = nullptr;
int32_t marker = 0;

TTHPluginNeed alphaNeed = {};
TTHPluginNeed betaNeed = {};
TTHPluginNeed newAlphaNeed = {};
TTHPluginNeed deltaNeed = {};
TTHPluginNeed zetaNeed = {};
TTHPluginNeed missingNeed = {};
TTHPluginNeed loopANeed = {};
TTHPluginNeed loopBNeed = {};

extern "C" __declspec(dllexport) int32_t TestMarker()
{
	return marker;
}

void OnFrame(void* context) {}

void UseHost()
{
	int32_t seven = 7;
	Host->Patch->WriteData(Host->szPluginId, (uint64_t)&marker, &seven, sizeof(seven), "TestMarker");
	Host->Events->Add(Host->szPluginId, TTHEvent::FrameTick, (void*)OnFrame, nullptr, 1000);

	if (fileName == "beta")
		Host->Events->Remove(Host->szPluginId, TTHEvent::FrameTick, (void*)OnFrame, nullptr);

	if (fileName == "custom" && !Host->Patch->WriteData("nobody", (uint64_t)&marker, &seven, sizeof(seven), "Stranger"))
		SetEnvironmentVariableA("TTH_TEST_STRANGER", "refused");
}

bool Start(const char** failure)
{
	UseHost();

	if (fileName == "delta")
	{
		*failure = "Test failure";
		return false;
	}

	char order[512] = {};
	GetEnvironmentVariableA("TTH_TEST_ORDER", order, sizeof(order));

	std::string started = order;
	if (!started.empty())
		started += ",";

	started += fileName;
	SetEnvironmentVariableA("TTH_TEST_ORDER", started.c_str());
	return true;
}

extern "C" __declspec(dllexport) bool TTHRegister(const MK12TTH::SDK* sdk, TTHPluginInfo* info)
{
	char path[MAX_PATH] = {};
	GetModuleFileNameA((HINSTANCE)&__ImageBase, path, MAX_PATH);

	fileName = path;
	fileName = fileName.substr(fileName.find_last_of('\\') + 1);
	fileName = fileName.substr(0, fileName.find_last_of('.'));
	Host = sdk;
	if (fileName == "unregistered" || sdk->version != TTH_SDK_VERSION)
		return false;

	alphaNeed.szId = "alpha";
	alphaNeed.szMinVersion = "1.0";
	betaNeed.szId = "beta";
	newAlphaNeed.szId = "alpha";
	newAlphaNeed.szMinVersion = "1.10";
	deltaNeed.szId = "delta";
	zetaNeed.szId = "zeta";
	missingNeed.szId = "missing";
	loopANeed.szId = "loopb";
	loopBNeed.szId = "loopa";

	info->szName = fileName.c_str();
	info->szVersion = "1.2";
	info->szAuthor = "Test";
	info->start = Start;

	if (fileName == "alpha")
		info->szName = "Alpha";
	else if (fileName == "beta")
		info->needs = &alphaNeed;
	else if (fileName == "aardvark")
		info->needs = &betaNeed;
	else if (fileName == "gamma")
		info->needs = &newAlphaNeed;
	else if (fileName == "epsilon")
		info->needs = &deltaNeed;
	else if (fileName == "eta")
		info->needs = &zetaNeed;
	else if (fileName == "theta")
		info->needs = &missingNeed;
	else if (fileName == "loopa")
		info->needs = &loopANeed;
	else if (fileName == "loopb")
		info->needs = &loopBNeed;
	else if (fileName == "custom")
		info->szId = "my_custom";
	else if (fileName == "spaced")
		info->szName = "Two Words";
	else if (fileName == "twin")
		info->szId = "alpha";

	if (info->needs)
		info->needCount = 1;

	return true;
}
