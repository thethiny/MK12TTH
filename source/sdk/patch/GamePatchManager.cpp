#include "GamePatchManager.h"

#include <MinHook.h>
#include <tlhelp32.h>

GamePatchManager* GamePatcher = new GamePatchManager();

namespace Patch {
	constexpr int MAX_FROZEN = 4096;

	HANDLE frozen[MAX_FROZEN];

	const char* KindName(Kind kind)
	{
		switch (kind)
		{
		case Kind::CallSite:
			return "call site";
		case Kind::Replace:
			return "replaced function";
		case Kind::EntryHook:
			return "entry hook";
		case Kind::Code:
			return "code";
		case Kind::Pointer:
			return "pointer";
		case Kind::Data:
			return "data";
		case Kind::Transient:
			return "transient";
		default:
			return "?";
		}
	}

	int FreezeOthers()
	{
		int count = 0;

		DWORD self = GetCurrentThreadId();
		DWORD process = GetCurrentProcessId();

		HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
		if (snapshot == INVALID_HANDLE_VALUE)
			return 0;

		THREADENTRY32 entry;
		entry.dwSize = sizeof(entry);
		for (BOOL more = Thread32First(snapshot, &entry); more && count < MAX_FROZEN; more = Thread32Next(snapshot, &entry))
		{
			if (entry.th32OwnerProcessID != process || entry.th32ThreadID == self)
				continue;

			HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, entry.th32ThreadID);
			if (!thread)
				continue;

			if (SuspendThread(thread) == (DWORD)-1)
			{
				CloseHandle(thread);
				continue;
			}

			frozen[count++] = thread;
		}

		CloseHandle(snapshot);
		return count;
	}

	void Thaw(int count)
	{
		for (int i = 0; i < count; i++)
		{
			ResumeThread(frozen[i]);
			CloseHandle(frozen[i]);
		}
	}

	bool Put(uint64_t address, const uint8_t* bytes, uint8_t size, Kind kind)
	{
		if (kind == Kind::Data || kind == Kind::Transient)
		{
			memcpy((void*)address, bytes, size);
			return true;
		}

		DWORD old;
		if (!VirtualProtect((void*)address, size, PAGE_EXECUTE_READWRITE, &old))
			return false;

		memcpy((void*)address, bytes, size);
		VirtualProtect((void*)address, size, old, &old);
		FlushInstructionCache(GetCurrentProcess(), (void*)address, size);
		return true;
	}

	void InitHookEngine()
	{
		static bool initialized = false;
		if (!initialized)
		{
			MH_Initialize();
			initialized = true;
		}
	}

	bool ProxyFunctionAt(uint64_t targetAddr, void* proxyFunc, void** originalFunc)
	{
		InitHookEngine();

		if (MH_CreateHook((LPVOID)targetAddr, proxyFunc, (LPVOID*)originalFunc) != MH_OK)
			return false;

		return MH_EnableHook((LPVOID)targetAddr) == MH_OK;
	}

	bool UnproxyFunctionAt(uint64_t targetAddr)
	{
		if (MH_DisableHook((LPVOID)targetAddr) != MH_OK)
			return false;

		return MH_RemoveHook((LPVOID)targetAddr) == MH_OK;
	}
}

bool GamePatchManager::Init(HMODULE module, const char* version)
{
	hModule = module;
	baseAddr = (uint64_t)module;
	szVersion = version;

	Tramp = Trampoline::MakeTrampoline(module);
	if (!Tramp)
	{
		printfError("Failed to create Trampoline!");
		return false;
	}

	return true;
}

// Records

Patch::Record* GamePatchManager::FindRecord(uint64_t address, Patch::Kind kind)
{
	for (size_t i = 0; i < records.size(); i++)
	{
		if (records[i].address == address && records[i].kind == kind && records[i].state == Patch::State::Applied)
			return &records[i];
	}

	return nullptr;
}

bool GamePatchManager::CanPatch(uint64_t addr, uint8_t len, Patch::Kind kind, const char* name)
{
	if (len == 0 || len > Patch::MAX_BYTES)
	{
		printfError("Patch %s is too big (%d bytes)", name, len);
		return false;
	}

	Patch::Record* other = nullptr;
	if (kind != Patch::Kind::Transient)
		other = FindOverlap(addr, len, kind);

	if (other)
	{
		printfError("Can't patch %s at %p, %s is already there", name, (void*)addr, other->szName);
		return false;
	}

	return true;
}

Patch::Record* GamePatchManager::FindOverlap(uint64_t addr, uint8_t len, Patch::Kind kind)
{
	bool rewritable = kind == Patch::Kind::Code || kind == Patch::Kind::Pointer || kind == Patch::Kind::Data;

	for (size_t i = 0; i < records.size(); i++)
	{
		Patch::Record* other = &records[i];
		if (other->state != Patch::State::Applied || other->kind == Patch::Kind::Transient)
			continue;

		if (addr >= other->address + other->size || other->address >= addr + len)
			continue;

		if (rewritable && other->address == addr && other->size == len && other->kind == kind)
			continue;

		return other;
	}

	return nullptr;
}

void GamePatchManager::AddRecord(const char* owner, uint64_t addr, const uint8_t* orig, uint8_t len, Patch::Kind kind, const char* name, void** originalOut)
{
	Patch::Record newRecord = {};
	newRecord.address = addr;
	newRecord.size = len;
	memcpy(newRecord.original, orig, len);
	memcpy(newRecord.written, (void*)addr, len);

	newRecord.kind = kind;
	newRecord.state = Patch::State::Applied;
	newRecord.szOwner = owner;
	newRecord.szName = name;
	newRecord.lpOriginalOut = originalOut;

	records.push_back(newRecord);
}

bool GamePatchManager::WriteRecorded(const char* owner, uint64_t address, const void* bytes, uint8_t size, Patch::Kind kind, const char* name)
{
	if (!address)
		return false;

	AcquireSRWLockExclusive(&lock);
	bool ok = CanPatch(address, size, kind, name);
	if (ok)
	{
		Patch::Record* existing = FindRecord(address, kind);

		uint8_t original[Patch::MAX_BYTES];
		memcpy(original, (const void*)address, size);

		ok = Patch::Put(address, (const uint8_t*)bytes, size, kind);
		if (ok && existing)
			memcpy(existing->written, bytes, size);
		else if (ok)
			AddRecord(owner, address, original, size, kind, name, nullptr);
	}

	ReleaseSRWLockExclusive(&lock);
	return ok;
}

// Patch

void GamePatchManager::PatchReturnAt(uint64_t addr, uint8_t size, const char* name)
{
	uint8_t bytes[Patch::MAX_BYTES];

	if (size == 0 || size > Patch::MAX_BYTES)
		return;

	bytes[0] = 0xC3;	// ret
	for (uint8_t i = 1; i < size; i++)
		bytes[i] = 0x90;	// nop

	WriteRecorded(szOwner, addr, bytes, size, Patch::Kind::Code, name);
}

void GamePatchManager::PatchConditionalToUnconditional(uint64_t addr, const char* name)
{
	uint8_t b0 = *(uint8_t*)addr;

	if (b0 >= 0x70 && b0 <= 0x7F)
	{
		uint8_t bytes[2];
		bytes[0] = 0xEB;	// jmp short
		bytes[1] = *(uint8_t*)(addr + 1);
		WriteRecorded(szOwner, addr, bytes, 2, Patch::Kind::Code, name);
	}
	else if (b0 == 0x0F)
	{
		int32_t offset = *(int32_t*)(addr + 2) + 1;

		uint8_t bytes[6];
		bytes[0] = 0xE9;	// jmp near
		memcpy(bytes + 1, &offset, 4);
		bytes[5] = 0x90;
		WriteRecorded(szOwner, addr, bytes, 6, Patch::Kind::Code, name);
	}
}

void GamePatchManager::RedirectCallTo(uint64_t addr, uint64_t newTarget, uint8_t opcodeSize, const char* name)
{
	if (opcodeSize == 0)
	{
		InstructionInfo info = ProcessPatch::ParseInstruction(addr);
		if (info.isValid)
			opcodeSize = info.dispOffset;
		else
			opcodeSize = 1;
	}

	uint8_t addrFieldSize = 4;
	uint8_t instrSize = opcodeSize + addrFieldSize;
	uint64_t nextInstr = addr + instrSize;
	int32_t newOffset = (int32_t)(newTarget - nextInstr);
	WriteRecorded(szOwner, addr + opcodeSize, &newOffset, addrFieldSize, Patch::Kind::Code, name);
}

bool GamePatchManager::ProxyCall(const char* owner, uint64_t addr, void* proxyFunc, void** originalFunc, PatchTypeEnum patchType, const char* name)
{
	if (!Tramp)
	{
		printfError("Trampoline not initialized!");
		return false;
	}

	uint64_t target = ProcessPatch::ResolveDestination(addr);
	if (!target)
	{
		*originalFunc = nullptr;
		return false;
	}

	AcquireSRWLockExclusive(&lock);
	bool ok = CanPatch(addr, 5, Patch::Kind::CallSite, name);
	if (ok)
	{
		uint8_t before[5];
		memcpy(before, (const void*)addr, 5);
		*originalFunc = (void*)target;
		Memory::VP::InjectHook(addr, Tramp->Jump(proxyFunc), patchType);
		AddRecord(owner, addr, before, 5, Patch::Kind::CallSite, name, nullptr);
	}

	ReleaseSRWLockExclusive(&lock);
	return ok;
}

uint64_t* GamePatchManager::ProxyCallAt(uint64_t addr, void* proxyFunc, PatchTypeEnum patchType, const char* name)
{
	void* originalFunc = nullptr;
	if (!ProxyCall(szOwner, addr, proxyFunc, &originalFunc, patchType, name))
		return nullptr;

	return (uint64_t*)originalFunc;
}

bool GamePatchManager::ReplaceFunctionWith(uint64_t addr, void* replacement, const char* name)
{
	return Replace(szOwner, addr, replacement, name);
}

bool GamePatchManager::Replace(const char* owner, uint64_t addr, void* replacement, const char* name)
{
	if (!Tramp)
	{
		printfError("Trampoline not initialized!");
		return false;
	}

	AcquireSRWLockExclusive(&lock);
	bool ok = CanPatch(addr, 5, Patch::Kind::Replace, name);
	if (ok)
	{
		uint8_t before[5];
		memcpy(before, (const void*)addr, 5);
		Memory::VP::InjectHook(addr, Tramp->Jump(replacement), PATCH_JUMP);
		AddRecord(owner, addr, before, 5, Patch::Kind::Replace, name, nullptr);
	}

	ReleaseSRWLockExclusive(&lock);
	return ok;
}

bool GamePatchManager::ProxyEntry(const char* owner, uint64_t targetAddr, void* proxyFunc, void** originalFunc, const char* name)
{
	AcquireSRWLockExclusive(&lock);
	bool ok = CanPatch(targetAddr, 5, Patch::Kind::EntryHook, name);
	if (ok)
	{
		uint8_t before[5];
		memcpy(before, (const void*)targetAddr, 5);
		ok = Patch::ProxyFunctionAt(targetAddr, proxyFunc, originalFunc);
		if (ok)
			AddRecord(owner, targetAddr, before, 5, Patch::Kind::EntryHook, name, originalFunc);
	}

	ReleaseSRWLockExclusive(&lock);

	if (ok)
		printfSuccess("%s entry hooked at %p", name, (void*)targetAddr);
	else
		printfError("Failed to hook %s at %p", name, (void*)targetAddr);

	return ok;
}

bool GamePatchManager::UnproxyFunctionAt(uint64_t targetAddr, const char* name)
{
	return Unproxy(szOwner, targetAddr, name);
}

bool GamePatchManager::Unproxy(const char* owner, uint64_t targetAddr, const char* name)
{
	AcquireSRWLockExclusive(&lock);
	Patch::Record* hooked = FindRecord(targetAddr, Patch::Kind::EntryHook);
	if (hooked && strcmp(hooked->szOwner, owner))
		hooked = nullptr;

	bool ok = hooked && Patch::UnproxyFunctionAt(targetAddr);
	if (ok)
	{
		hooked->state = Patch::State::Restored;
		if (hooked->lpOriginalOut)
			*hooked->lpOriginalOut = (void*)targetAddr;
	}

	ReleaseSRWLockExclusive(&lock);

	if (ok)
		printfSuccess("%s unhooked", name);
	else
		printfError("Failed to unhook %s", name);

	return ok;
}

// Write

bool GamePatchManager::WriteCode(uint64_t address, const void* bytes, uint8_t size, const char* name)
{
	return WriteRecorded(szOwner, address, bytes, size, Patch::Kind::Code, name);
}

bool GamePatchManager::WritePointer(void** address, void* value, const char* name)
{
	return WriteRecorded(szOwner, (uint64_t)address, &value, sizeof(void*), Patch::Kind::Pointer, name);
}

bool GamePatchManager::WriteData(void* address, const void* bytes, uint8_t size, const char* name)
{
	return WriteRecorded(szOwner, (uint64_t)address, bytes, size, Patch::Kind::Data, name);
}

void GamePatchManager::WriteTransient(void* address, const void* bytes, uint8_t size, const char* name)
{
	WriteRecorded(szOwner, (uint64_t)address, bytes, size, Patch::Kind::Transient, name);
}

// Undo

bool GamePatchManager::UndoWrite(Patch::Record* rec)
{
	bool stillOurs = memcmp((void*)rec->address, rec->written, rec->size) == 0;
	if (!stillOurs)
	{
		rec->state = Patch::State::Kept;
		return false;
	}

	bool undone = Patch::Put(rec->address, rec->original, rec->size, rec->kind);
	if (undone)
		rec->state = Patch::State::Restored;

	return undone;
}

int GamePatchManager::Undo(const char* onlyOwner)
{
	int undone = 0;
	int queued = 0;

	AcquireSRWLockExclusive(&lock);
	int held = Patch::FreezeOthers();

	// Bytes
	for (int i = (int)records.size() - 1; i >= 0; i--)
	{
		Patch::Record* rec = &records[i];
		if (rec->state != Patch::State::Applied || (onlyOwner && strcmp(rec->szOwner, onlyOwner)))
			continue;

		if (rec->kind == Patch::Kind::EntryHook)
		{
			if (memcmp((void*)rec->address, rec->written, rec->size))
				rec->state = Patch::State::Kept;
			else if (MH_QueueDisableHook((LPVOID)rec->address) == MH_OK)
				queued++;
		}
		else if (rec->kind != Patch::Kind::Transient && UndoWrite(rec))
			undone++;
	}

	Patch::Thaw(held);

	// Unhook
	if (queued && MH_ApplyQueued() == MH_OK)
	{
		for (int i = (int)records.size() - 1; i >= 0; i--)
		{
			Patch::Record* rec = &records[i];
			if (rec->state != Patch::State::Applied || rec->kind != Patch::Kind::EntryHook || (onlyOwner && strcmp(rec->szOwner, onlyOwner)))
				continue;

			if (memcmp((void*)rec->address, rec->original, rec->size))
				continue;

			rec->state = Patch::State::Restored;
			if (rec->lpOriginalOut)
				*rec->lpOriginalOut = (void*)rec->address;

			undone++;
		}
	}

	ReportKept();
	ReleaseSRWLockExclusive(&lock);
	return undone;
}

void GamePatchManager::ReportKept()
{
	for (size_t i = 0; i < records.size(); i++)
	{
		Patch::Record* rec = &records[i];
		if (rec->state == Patch::State::Kept && !rec->reported)
		{
			rec->reported = true;
			printfWarning("%s (%s) was changed by something else, left it as is", rec->szName, Patch::KindName(rec->kind));
		}
	}
}

int GamePatchManager::UndoAll()
{
	return Undo(nullptr);
}

int GamePatchManager::UndoOwner(const char* owner)
{
	if (!owner)
		return 0;

	return Undo(owner);
}

size_t GamePatchManager::PatchCount()
{
	AcquireSRWLockShared(&lock);
	size_t count = records.size();
	ReleaseSRWLockShared(&lock);
	return count;
}

int GamePatchManager::AppliedCount()
{
	int count = 0;
	AcquireSRWLockShared(&lock);
	for (size_t i = 0; i < records.size(); i++)
	{
		if (records[i].kind != Patch::Kind::Transient && records[i].state == Patch::State::Applied)
			count++;
	}

	ReleaseSRWLockShared(&lock);
	return count;
}

bool GamePatchManager::GetPatch(size_t index, Patch::Record& out)
{
	AcquireSRWLockShared(&lock);
	bool ok = index < records.size();
	if (ok)
		out = records[index];

	ReleaseSRWLockShared(&lock);
	return ok;
}
