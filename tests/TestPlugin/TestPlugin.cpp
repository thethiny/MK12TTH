//#define TTH_PLUGIN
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
TTHPluginNeed loopCNeed = {};
TTHPluginNeed optionalDeltaNeed = {};
TTHPluginNeed optionalMissingNeed = {};
TTHPluginNeed offlineNeed = {};
TTHPluginNeed forceNeed = {};
TTHPluginNeed optionalForceNeed = {};
TTHPluginNeed unknownFeatureNeed = {};
TTHPluginNeed packBaseNeed = {};
TTHPluginNeed optionalPackFailNeed = {};

struct OldNeed {
	const char*		szId;
	const char*		szMinVersion;
};

OldNeed oldNeeds[2] = {};

typedef int32_t	(SharedType)(int32_t x);
typedef int32_t	(ListenerType)(int32_t value, void* context);

SharedType* SharedOriginal = nullptr;
SharedType* OtherOriginal = nullptr;

std::string FileName()
{
	char path[MAX_PATH] = {};
	GetModuleFileNameA((HINSTANCE)&__ImageBase, path, MAX_PATH);

	std::string name = path;
	name = name.substr(name.find_last_of('\\') + 1);
	return name.substr(0, name.find_last_of('.'));
}

extern "C" __declspec(dllexport) uint32_t TTHSdkVersion()
{
	if (FileName() == "oldsdk")
		return 1;

	return TTH_SDK_VERSION;
}

extern "C" __declspec(dllexport) int32_t TestMarker()
{
	return marker;
}

extern "C" __declspec(dllexport) int32_t TestUndo()
{
	return Host->Patch->Undo(Host->szPluginId);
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

// Shared Hooks

uint64_t HostExport(const char* name)
{
	return (uint64_t)GetProcAddress(GetModuleHandleA(nullptr), name);
}

int32_t SharedProxy(int32_t x)
{
	int32_t result = SharedOriginal(x);

	TTHListener listener = {};
	for (int32_t i = 0; Host->Hooks->GetListener(Host->szPluginId, "SharedHook", i, &listener); i++)
		result = ((ListenerType*)listener.function)(result, listener.context);

	return result;
}

int32_t OtherProxy(int32_t x)
{
	return OtherOriginal(x);
}

int32_t AddDigit(int32_t value, void* context)
{
	return value * 10 + (int32_t)(intptr_t)context;
}

void UsePackage()
{
	int32_t value = 0;
	SharedType* unused = nullptr;

	if (fileName == "packbase")
	{
		value = 1;
		Host->Hooks->Place(Host->szPluginId, "SharedHook", HostExport("SharedTarget"), (void*)SharedProxy, (void**)&SharedOriginal);
		Host->Patch->WriteData(Host->szPluginId, HostExport("SharedValue"), &value, sizeof(value), "PackValue");
	}
	else if (fileName == "packlisten")
	{
		value = 2;
		Host->Hooks->Listen(Host->szPluginId, "SharedHook", (void*)AddDigit, (void*)1);
		if (Host->Patch->WriteData(Host->szPluginId, HostExport("SharedValue"), &value, sizeof(value), "ListenValue"))
			SetEnvironmentVariableA("TTH_TEST_SHARED_WRITE", "written");

		if (!Host->Patch->ProxyEntry(Host->szPluginId, HostExport("SharedTarget"), (void*)OtherProxy, (void**)&unused, "SecondHook"))
			SetEnvironmentVariableA("TTH_TEST_SECOND_HOOK", "refused");
	}
	else if (fileName == "packlate")
	{
		Host->Hooks->Listen(Host->szPluginId, "SharedHook", (void*)AddDigit, (void*)2);
		if (!Host->Hooks->Place(Host->szPluginId, "SharedHook", HostExport("SharedOther"), (void*)OtherProxy, (void**)&unused))
			SetEnvironmentVariableA("TTH_TEST_SECOND_PLACE", "refused");

		int16_t half = 7;
		if (!Host->Patch->WriteData(Host->szPluginId, HostExport("SharedValue") + 1, &half, sizeof(half), "LateValue"))
			SetEnvironmentVariableA("TTH_TEST_PARTIAL", "refused");
	}
	else if (fileName == "packfail")
		Host->Hooks->Place(Host->szPluginId, "FailHook", HostExport("SharedOther"), (void*)OtherProxy, (void**)&OtherOriginal);
	else if (fileName == "packorphan" && !Host->Hooks->Listen(Host->szPluginId, "FailHook", (void*)AddDigit, (void*)3))
		SetEnvironmentVariableA("TTH_TEST_ORPHAN", "refused");
	else if (fileName == "rival")
	{
		value = 3;
		Host->Patch->WriteData(Host->szPluginId, HostExport("SharedValue"), &value, sizeof(value), "RivalValue");
		Host->Patch->ProxyEntry(Host->szPluginId, HostExport("SharedTarget"), (void*)OtherProxy, (void**)&unused, "RivalHook");
	}
}

void OnBetaEntry()
{
	SetEnvironmentVariableA("TTH_TEST_PICKED", "beta");
}

bool Start(const char** failure)
{
	UseHost();
	UsePackage();

	if (fileName == "delta" || fileName == "packfail")
	{
		*failure = "Test failure";
		return false;
	}

	if (fileName == "beta" && Host->MainMenu->AddEntry(Host->szPluginId, L"BETA MODE", L"Beta's entry", OnBetaEntry)
		&& !Host->MainMenu->AddEntry("missing", L"NOPE", L"", OnBetaEntry))
		SetEnvironmentVariableA("TTH_TEST_MAINMENU", "ok");

	// Its own folder only, while it starts
	if (fileName == "alpha" && Host->Content->AddFolder(Host->szPluginId, nullptr) && Host->Content->AddFolder(Host->szPluginId, "Skins")
		&& !Host->Content->AddFolder(Host->szPluginId, "..\\Other") && !Host->Content->AddFolder(Host->szPluginId, "C:\\Content")
		&& !Host->Content->AddFolder("missing", nullptr))
		SetEnvironmentVariableA("TTH_TEST_CONTENT", "ok");

	if (fileName == "optmissing" && !Host->Has("missing") && Host->Has("featon") && Host->Has(ModId::PRIVATE_SERVER) && !Host->Has(ModId::MOD_LOADER))
		SetEnvironmentVariableA("TTH_TEST_HAS", "ok");

	char order[512] = {};
	GetEnvironmentVariableA("TTH_TEST_ORDER", order, sizeof(order));

	std::string started = order;
	if (!started.empty())
		started += ",";

	started += fileName;
	SetEnvironmentVariableA("TTH_TEST_ORDER", started.c_str());
	return true;
}

void FillNeeds()
{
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
	loopCNeed.szId = "loopa";

	optionalDeltaNeed.szId = "delta";
	optionalDeltaNeed.optional = true;
	optionalMissingNeed.szId = "missing";
	optionalMissingNeed.optional = true;

	offlineNeed.szId = ModId::PRIVATE_SERVER;
	offlineNeed.kind = TTHNeedKind::Feature;
	forceNeed.szId = ModId::MOD_LOADER;
	forceNeed.kind = TTHNeedKind::Feature;
	optionalForceNeed.szId = ModId::MOD_LOADER;
	optionalForceNeed.kind = TTHNeedKind::Feature;
	optionalForceNeed.optional = true;
	unknownFeatureNeed.szId = "bNoSuchFeature";
	unknownFeatureNeed.kind = TTHNeedKind::Feature;

	packBaseNeed.szId = "packbase";
	optionalPackFailNeed.szId = "packfail";
	optionalPackFailNeed.optional = true;

	oldNeeds[0].szId = "alpha";
	oldNeeds[0].szMinVersion = "1.0";
	oldNeeds[1].szId = "my_custom";
}

extern "C" __declspec(dllexport) bool TTHRegister(const MK12TTH::SDK* sdk, TTHPluginInfo* info)
{
	fileName = FileName();
	Host = sdk;
	if (fileName == "unregistered" || sdk->version != TTH_SDK_VERSION)
		return false;

	FillNeeds();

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
	else if (fileName == "loopc")
		info->needs = &loopCNeed;
	else if (fileName == "custom")
		info->szId = "my_custom";
	else if (fileName == "spaced")
		info->szName = "Two Words";
	else if (fileName == "twin")
		info->szId = "alpha";
	else if (fileName == "twinnew")
	{
		info->szId = "alpha";
		info->szVersion = "1.3";
	}
	else if (fileName == "optfail")
		info->needs = &optionalDeltaNeed;
	else if (fileName == "optmissing")
		info->needs = &optionalMissingNeed;
	else if (fileName == "featon")
		info->needs = &offlineNeed;
	else if (fileName == "featoff")
		info->needs = &forceNeed;
	else if (fileName == "featopt")
		info->needs = &optionalForceNeed;
	else if (fileName == "featnone")
		info->needs = &unknownFeatureNeed;
	else if (fileName == "oldsdk")
	{
		info->needs = (const TTHPluginNeed*)oldNeeds;
		info->needCount = 2;
	}
	else if (fileName == "packbase" || fileName == "packfail")
		info->szPackage = "pack";
	else if (fileName == "packlisten" || fileName == "packlate")
	{
		info->szPackage = "pack";
		info->needs = &packBaseNeed;
	}
	else if (fileName == "packdupe")
	{
		info->szId = "packbase";
		info->szPackage = "pack";
	}
	else if (fileName == "packorphan")
	{
		info->szPackage = "pack";
		info->needs = &optionalPackFailNeed;
	}
	else if (fileName == "rival")
		info->szPackage = "other";

	if (info->needs && !info->needCount)
		info->needCount = 1;

	return true;
}
