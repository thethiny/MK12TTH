#include "sdk/patch/GamePatchManager.h"
#include <cstdio>
#include <cstring>

const SdkHookInfo HookInfo = { "PatchTest", L"PatchTest", "test" };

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

#pragma optimize("", off)
extern "C" __declspec(noinline) int TargetA(int x)
{
	return x + 1;
}

extern "C" __declspec(noinline) int CallerA(int x)
{
	return TargetA(x) * 2;
}

extern "C" __declspec(noinline) int TargetB(int x)
{
	return x + 2;
}

extern "C" __declspec(noinline) int TargetC(int x)
{
	return x + 3;
}

extern "C" __declspec(noinline) int LimitFrames()
{
	return 1800;
}
#pragma optimize("", on)

typedef int (TargetType)(int x);
TargetType* OriginalA = nullptr;
TargetType* OriginalC = nullptr;

int ProxyA(int x)
{
	return OriginalA(x) + 100;
}

int ReplacementB(int x)
{
	return 7;
}

int ProxyC(int x)
{
	return OriginalC(x) + 1000;
}

void* const VTable[2] = { (void*)&TargetA, (void*)&TargetB };
volatile int32_t setting = 5;
volatile int32_t changedByGame = 9;
volatile uint8_t stateFlag = 1;

struct Snapshot {
	uint64_t	address;
	int			size;
	uint8_t		bytes[Patch::MAX_BYTES];
};

void Take(Snapshot& out, const void* address, int size)
{
	out.address = (uint64_t)address;
	out.size = size;
	memcpy(out.bytes, address, size);
}

bool Same(const Snapshot& before)
{
	return memcmp((const void*)before.address, before.bytes, before.size) == 0;
}

uint64_t FindCall(void* function, void* target)
{
	uint8_t* at = (uint8_t*)function;
	for (int i = 0; i < 64; i++)
	{
		if (at[i] != 0xE8 && at[i] != 0xE9)	// call, jmp
			continue;

		uint64_t callAddr = (uint64_t)(at + i);
		if (ProcessPatch::ResolveDestination(callAddr) == (uint64_t)target)
			return callAddr;
	}

	return 0;
}

uint64_t FindImmediate(void* function, uint32_t value)
{
	uint8_t* at = (uint8_t*)function;
	for (int i = 0; i < 32; i++)
	{
		if (at[i] == 0xB8 && *(uint32_t*)(at + i + 1) == value)	// mov eax, imm32
			return (uint64_t)(at + i + 1);
	}

	return 0;
}

volatile LONG running = 1;
volatile LONG calls = 0;

DWORD WINAPI Runner(LPVOID)
{
	while (running)
	{
		CallerA(1);
		TargetB(1);
		TargetC(1);
		InterlockedIncrement(&calls);
	}

	return 0;
}

const char* StateName(Patch::State state)
{
	if (state == Patch::State::Restored)
		return "restored";

	if (state == Patch::State::Kept)
		return "kept";

	return "applied";
}

void PatchEverything(uint64_t callAt, uint64_t limitAt)
{
	Check(GamePatcher->ProxyCallAt(callAt, (void*)ProxyA, &OriginalA, PATCH_CALL, "CallSite"), "call site proxied");
	Check(GamePatcher->ReplaceFunctionWith((uint64_t)&TargetB, (void*)ReplacementB, "Replace"), "function replaced");
	Check(GamePatcher->ProxyFunctionAt((uint64_t)&TargetC, (void*)ProxyC, &OriginalC, "EntryHook"), "entry hooked");

	uint32_t frames = 600;
	Check(GamePatcher->WriteCode(limitAt, &frames, sizeof(frames), "Code"), "code written");
	Check(GamePatcher->WritePointer((void**)&VTable[1], (void*)&TargetC, "Pointer"), "vtable slot written");

	int32_t value = 1;
	Check(GamePatcher->WriteData((void*)&setting, &value, sizeof(value), "Data"), "setting written");
	value = 2;
	Check(GamePatcher->WriteData((void*)&setting, &value, sizeof(value), "Data"), "setting written again");
	Check(GamePatcher->WriteData((void*)&changedByGame, &value, sizeof(value), "DataChanged"), "value written");

	uint8_t flag = 0;
	GamePatcher->WriteTransient((void*)&stateFlag, &flag, sizeof(flag), "Transient");

	// Overlaps
	void* unused = nullptr;
	Check(!GamePatcher->ProxyCallAt(callAt, (void*)ProxyA, &unused, PATCH_CALL, "Twice"), "second patch on the same call site refused");
	Check(!GamePatcher->WriteCode(callAt + 1, &frames, sizeof(frames), "Overlap"), "code write inside a proxied call refused");
	Check(!GamePatcher->ReplaceFunctionWith((uint64_t)&TargetC, (void*)ReplacementB, "OverEntryHook"), "replace over an entry hook refused");
	Check(!GamePatcher->Unproxy("SomeoneElse", (uint64_t)&TargetC, "OtherOwner"), "another owner's unhook refused");
}

void CheckPatched()
{
	Check(CallerA(1) == 204, "call site goes through the proxy");
	Check(TargetB(1) == 7, "replacement runs");
	Check(TargetC(1) == 1004, "entry hook runs, original callable");
	Check(LimitFrames() == 600, "code reads the new immediate");
	Check(*(void* volatile*)&VTable[1] == (void*)&TargetC, "vtable slot points at ours");
	Check(setting == 2 && stateFlag == 0, "values written");
}

void CheckUndone(Snapshot* before)
{
	const char* names[6] = { "call site", "replaced function", "entry hook", "code", "vtable", "setting" };
	for (int i = 0; i < 6; i++)
	{
		char what[96];
		snprintf(what, sizeof(what), "%s byte for byte as before", names[i]);
		Check(Same(before[i]), what);
	}

	Check(stateFlag == 0, "transient write not put back");
	Check(changedByGame == 42, "a value the game changed since is left alone");
	Check(OriginalC == &TargetC, "entry hook's original points at the function again");
	Check(CallerA(1) == 4 && TargetB(1) == 3 && TargetC(1) == 4 && LimitFrames() == 1800, "the game's code runs as before");
}

void PrintRecords()
{
	size_t count = GamePatcher->PatchCount();
	for (size_t i = 0; i < count; i++)
	{
		Patch::Record record;
		if (GamePatcher->GetPatch(i, record))
			printf("  %-14s %-18s %s\n", record.szName, Patch::KindName(record.kind), StateName(record.state));
	}
}

int main()
{
	printf("PatchTest\n");
	GamePatcher->Init(GetModuleHandle(nullptr), "test");

	uint64_t callAt = FindCall((void*)&CallerA, (void*)&TargetA);

	uint64_t limitAt = FindImmediate((void*)&LimitFrames, 1800);
	Check(callAt != 0, "found CallerA's call to TargetA");
	Check(limitAt != 0, "found LimitFrames' immediate");
	if (!callAt || !limitAt)
		return 1;

	Snapshot before[6];
	Take(before[0], (void*)callAt, Patch::MAX_BYTES);
	Take(before[1], (void*)&TargetB, Patch::MAX_BYTES);
	Take(before[2], (void*)&TargetC, Patch::MAX_BYTES);
	Take(before[3], (void*)limitAt, Patch::MAX_BYTES);
	Take(before[4], (void*)&VTable[0], sizeof(VTable));
	Take(before[5], (void*)&setting, sizeof(setting));

	HANDLE thread = CreateThread(nullptr, 0, Runner, nullptr, 0, nullptr);

	printf("Patch\n");
	PatchEverything(callAt, limitAt);
	CheckPatched();
	changedByGame = 42;
	Sleep(50);

	printf("Undo\n");
	Check(GamePatcher->UndoOwner("SomeoneElse") == 0, "another owner's undo touches nothing");
	Check(CallerA(1) == 204, "still patched after another owner's undo");

	int restored = GamePatcher->UndoAll();
	printf("  %d restored, runner made %ld calls\n", restored, calls);
	Check(restored == 6, "6 patches put back (transient and the game's own change left)");
	CheckUndone(before);
	Check(GamePatcher->UndoAll() == 0, "a second undo changes nothing");

	running = 0;
	WaitForSingleObject(thread, 5000);
	CloseHandle(thread);
	PrintRecords();

	printf("%s: %d failed\n", failures ? "FAILED" : "PASSED", failures);

	if (failures)
		return 1;

	return 0;
}
