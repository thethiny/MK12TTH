#include "sdk/game/mkutils.h"
#include "GameBuild.h"

#include "sdk/core/LogFile.h"
#include "sdk/patch/GamePatchManager.h"
#include <vector>

#pragma comment(lib, "version.lib")

namespace GameBuild {
	PlatformKind	platform		= PlatformKind::Unknown;
	bool			entryRead		= false;
	bool			modifiedBuild	= false;
	int				changelist		= 0;
	std::string		pakKey;

	bool ReadStackMove(const uint8_t* code, uint8_t offset, uint8_t* stack)
	{
		if (code[0] != 0xC7 || code[2] != 0x24)
			return false;

		if (offset == 0 && code[1] == 0x04)
		{
			memcpy(stack, code + 3, 4);
			return true;
		}

		if (offset != 0 && code[1] == 0x44 && code[3] == offset)
		{
			memcpy(stack + offset, code + 4, 4);
			return true;
		}

		return false;
	}

	// The game builds the key from 3 functions that write their stuff in memory and copy it into the key
	bool ReadPakKey(uint8_t* key)
	{
		if (PatternsMgr->pPakKeyFirst.empty() || PatternsMgr->pPakKeySecond.empty() || PatternsMgr->pPakKeyThird.empty())
			return false;

		uint8_t* first = (uint8_t*)GamePatcher->SearchPattern(PatternsMgr->pPakKeyFirst);
		uint8_t* second = (uint8_t*)GamePatcher->SearchPattern(PatternsMgr->pPakKeySecond);
		uint8_t* third = (uint8_t*)GamePatcher->SearchPattern(PatternsMgr->pPakKeyThird);
		if (!first || !second || !third)
			return false;

		// First one copied in reverse from memory
		uint8_t firstStack[8] = {};
		uint8_t firstLast = first[4];
		if (firstLast >= sizeof(firstStack) || !ReadStackMove(first + 5, 0, firstStack) || !ReadStackMove(first + 12, 4, firstStack))
			return false;

		for (int i = 0; i <= firstLast; i++)
			key[i] = firstStack[firstLast - i];

		uint8_t thirdStack[8] = {};
		uint8_t thirdStart = third[28];
		if (thirdStart + sizeof(thirdStack) > 32 || !ReadStackMove(third, 0, thirdStack) || !ReadStackMove(third + 10, 4, thirdStack))
			return false;

		memcpy(key + thirdStart, thirdStack, sizeof(thirdStack));

		uint8_t secondStack[16] = {};
		uint8_t secondStart = second[57];
		if (secondStart + sizeof(secondStack) > 32 || !ReadStackMove(second, 0, secondStack) || !ReadStackMove(second + 12, 4, secondStack)
			|| !ReadStackMove(second + 23, 8, secondStack) || !ReadStackMove(second + 31, 12, secondStack))
			return false;

		memcpy(key + secondStart, secondStack, sizeof(secondStack));

		// Swap bytes 25 and 31 first
		uint8_t swap = key[25];
		key[25] = key[31];
		key[31] = swap;
		return true;
	}

	bool ReadEntryBytes(uint8_t* entry, DWORD size)
	{
		wchar_t path[MAX_PATH] = {};
		GetModuleFileNameW(nullptr, path, MAX_PATH);

		HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE)
			return false;

		uint8_t headers[0x1000] = {};
		DWORD got = 0;
		bool isRead = ReadFile(file, headers, sizeof(headers), &got, nullptr) && got > sizeof(IMAGE_DOS_HEADER);

		if (isRead)
		{
			IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)headers;
			isRead = dos->e_magic == IMAGE_DOS_SIGNATURE && dos->e_lfanew > 0
				&& (DWORD)dos->e_lfanew + sizeof(IMAGE_NT_HEADERS64) <= got;
		}

		DWORD offset = 0;
		if (isRead)
		{
			IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)(headers + ((IMAGE_DOS_HEADER*)headers)->e_lfanew);
			DWORD entryRva = nt->OptionalHeader.AddressOfEntryPoint;
			IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
			bool isFound = false;

			isRead = nt->Signature == IMAGE_NT_SIGNATURE && nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC && entryRva != 0;

			for (WORD i = 0; isRead && i < nt->FileHeader.NumberOfSections; i++)
			{
				if ((uint8_t*)&section[i + 1] > headers + got)
					break;

				DWORD length = section[i].Misc.VirtualSize;
				if (section[i].SizeOfRawData > length)
					length = section[i].SizeOfRawData;

				if (entryRva >= section[i].VirtualAddress && entryRva < section[i].VirtualAddress + length)
				{
					offset = entryRva - section[i].VirtualAddress + section[i].PointerToRawData;
					isFound = true;
					break;
				}
			}

			isRead = isFound;
		}

		if (isRead)
		{
			LARGE_INTEGER position = {};
			position.QuadPart = offset;
			isRead = SetFilePointerEx(file, position, nullptr, FILE_BEGIN) && ReadFile(file, entry, size, &got, nullptr) && got == size; // WinApi call
		}

		CloseHandle(file);
		return isRead;
	}

	int ReadChangelist()
	{
		wchar_t path[MAX_PATH] = {};
		GetModuleFileNameW(nullptr, path, MAX_PATH);

		DWORD dummy = 0;
		DWORD size = GetFileVersionInfoSizeW(path, &dummy); // WinApi call
		if (!size)
			return 0;

		std::vector<uint8_t> data(size);
		if (!GetFileVersionInfoW(path, 0, size, data.data())) // WinApi call
			return 0;

		DWORD language = 0x040904B0;
		struct Translation
		{
			WORD Language;
			WORD CodePage;
		};

		Translation* translation = nullptr;
		UINT length = 0;
		if (VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", (LPVOID*)&translation, &length) && length >= sizeof(Translation)) // WinApi call
			language = (DWORD)translation->Language << 16 | translation->CodePage;

		wchar_t query[64] = {};
		swprintf(query, 64, L"\\StringFileInfo\\%04X%04X\\ProductVersion", language >> 16, language & 0xFFFF);

		wchar_t* version = nullptr;
		if (!VerQueryValueW(data.data(), query, (LPVOID*)&version, &length) || !version)
			return 0;

		wchar_t* marker = wcsstr(version, L"CL-");
		if (!marker)
			return 0;

		return (int)wcstol(marker + 3, nullptr, 10); // CRT call
	}

	PlatformKind Platform()
	{
		return platform;
	}

	const char* PlatformName()
	{
		switch (platform)
		{
		case PlatformKind::Steam:
			return "Steam";
		case PlatformKind::Epic:
			return "Epic";
		case PlatformKind::Xbox:
			return "Xbox";
		default:
			return "Unknown";
		}
	}

	bool IsModifiedBuild()
	{
		return modifiedBuild;
	}

	int Changelist()
	{
		return changelist;
	}

	const std::string& PakKey()
	{
		return pakKey;
	}

	bool Hook()
	{
		printf("\n==ReadGameBuild==\n");

		if (!PatternsMgr->pPlatformSteam.empty() && GamePatcher->SearchPattern(PatternsMgr->pPlatformSteam))
			platform = PlatformKind::Steam;
		else if (!PatternsMgr->pPlatformEpic.empty() && GamePatcher->SearchPattern(PatternsMgr->pPlatformEpic))
			platform = PlatformKind::Epic;
		else if (!PatternsMgr->pPlatformXbox.empty() && GamePatcher->SearchPattern(PatternsMgr->pPlatformXbox))
			platform = PlatformKind::Xbox;

		changelist = ReadChangelist();

		// Genuine exe entry stub, same on Steam/Epic/Xbox from CL-878731 to CL-1151032 (I did not have earlier versions to check and too lazy to do steamdepot)
		// Hardcoded on purpose. I don't want people to be able to edit it since it's not really a customizable thing.
		static const uint8_t genuineStub[] = { 0x48, 0x8D, 0x64, 0x24, 0xD8, 0x50, 0x51, 0x52, 0x80, 0x3D, 0xD1, 0xFF };

		uint8_t entry[sizeof(genuineStub)] = {};
		if (ReadEntryBytes(entry, sizeof(entry)))
		{
			entryRead = true;
			modifiedBuild = memcmp(entry, genuineStub, sizeof(genuineStub)) != 0;
		}

		if (platform == PlatformKind::Unknown)
			printfWarning("[GameBuild]::Platform not found, check the pPlatform patterns in the ini");
		else
			printfInfo(Show::Always, "[GameBuild]::%s build, CL-%d", PlatformName(), changelist);

		if (!entryRead)
			printfWarning("[GameBuild]::Entry point of the exe could not be checked");
		else if (modifiedBuild)
			printfInfo(Show::Always, "[GameBuild]::Detected game build but failed to determine dist");

		uint8_t key[32] = {};
		if (ReadPakKey(key))
		{
			char text[3 + sizeof(key) * 2] = "0x";
			for (size_t i = 0; i < sizeof(key); i++)
				snprintf(text + 2 + i * 2, 3, "%02X", key[i]);

			pakKey = text;
		}

		if (pakKey.empty())
			printfWarning("[GameBuild]::Pak key not found, check the pPakKey patterns in the ini");
		else if (SettingsMgr->ShouldLog(Log::Verbose))
			printf("[GameBuild]::Pak Key: %s\n", pakKey.c_str());

		// Never fails, features decide for themselves how to handle unknowns
		return true;
	}
}
