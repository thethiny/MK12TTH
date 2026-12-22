#include "sdk/game/mkutils.h"
#include "NameTable.h"

#include "sdk/core/Events.h"
#include "sdk/core/Features.h"
#include "sdk/core/HookInfo.h"
#include "sdk/patch/GamePatchManager.h"
#include <fstream>
#include <iostream>

HookMetadata::SwapTable				HookMetadata::FSwapTable;

namespace NameTable {
	uint64_t FindNameFunction(const std::string& pattern, const char* name, uint64_t callOffset, uint64_t backToStart)
	{
		uint64_t patAddr = GamePatcher->ResolvePattern(pattern, name);
		if (!patAddr)
			return 0;

		if (!MK12::FNameToWStr)
			MK12::FNameToWStr = (MK12::FNameToWStrType*)ProcessPatch::ResolveDestination(patAddr + callOffset);

		uint64_t start = patAddr - backToStart;
		if (*(uint8_t*)start != 0x48)
		{
			printfError("%s start not found!", name);
			return 0;
		}

		return start;
	}

	bool UNameTableGetter()
	{
		printf("\n==UNameObjectGetter==\n");

		uint64_t patAddr = GamePatcher->ResolvePattern(PatternsMgr->pUNameObjGetPat, "UNameObjGet");
		if (!patAddr)
			return false;

		uint64_t* lpPattern = (uint64_t*)patAddr;
		uint64_t UNameMain	= ProcessPatch::ResolveDestination((uint64_t)lpPattern, 2, 7, 4) - 0x8;
		uint64_t UNameSub	= ProcessPatch::ResolveDestination((uint64_t)lpPattern + 0x12, 3, 7, 4);

		if (SettingsMgr->ShouldLog(Log::Verbose))
		{
			printf("UNameMain Object found at: %p\n", (uint64_t*)UNameMain);
			printf("UNameSub Object found at: %p\n", (uint64_t*)UNameSub);
		}

		MK12::UNameTable = (MK12UE::UNameTableStruct*)UNameSub;
		MK12::UMainNameTable = (MK12UE::UNameTableMainStruct*)UNameMain;

		printfSuccess("UName Objects Saved!\n");

		printf("\n==InitializeNameTableProxy==\n");

		uint64_t InitNameTableFuncAddr = (uint64_t)lpPattern + 0x22;
		if (*(uint8_t*)InitNameTableFuncAddr != 0xE8)
		{
			printfError("InitializeNameTable Function not found!\n");
			return false;
		}

		if (SettingsMgr->ShouldLog(Log::Verbose))
		{
			printf("InitializeNameTable Function found at: %p\n", (uint64_t*)InitNameTableFuncAddr);
		}

		MK12::InitializeNameTable = (MK12::InitializeNameTableType*)ProcessPatch::ResolveDestination(InitNameTableFuncAddr);
		printfSuccess("InitializeNameTableFunction!\n");

		return true;
	}

	bool Hook()
	{
		printf("\n==NameTableHooks==\n");
		MK12::ReadFNameToWStrWithIdStart = (uint64_t*)FindNameFunction(PatternsMgr->pFPathLoadPat, "FPathLoad", 0xB, 0x6F);
		MK12::ReadFNameToWStrNoIdStart = (uint64_t*)FindNameFunction(PatternsMgr->pFPath2LoadPat, "FPath2Load", 0xB, 0x55);
		MK12::ReadFNameToWStrCommonStart = (uint64_t*)FindNameFunction(PatternsMgr->pFPathCLoadPat, "FPathCLoad", 0x0, 0x10);
		if (!MK12::ReadFNameToWStrWithIdStart || !MK12::ReadFNameToWStrNoIdStart || !MK12::ReadFNameToWStrCommonStart
		   || !MK12::FNameToWStr || !UNameTableGetter()
		)
		{
			printfError("Name Table not working!");
			return false;
		}

		GamePatcher->ReplaceFunctionWith((uint64_t)MK12::ReadFNameToWStrWithIdStart, MK12::Remake::FNameInfoToWStringWithId, "FPathLoad");
		GamePatcher->ReplaceFunctionWith((uint64_t)MK12::ReadFNameToWStrNoIdStart, MK12::Remake::FNameInfoToWStringNoId, "FPath2Load");
		GamePatcher->ReplaceFunctionWith((uint64_t)MK12::ReadFNameToWStrCommonStart, MK12::Remake::FNameInfoToWString, "FPathCLoad");
		printfSuccess("Name Table On");
		return true;
	}

	int StringSwaps()
	{
		printf("\n==Swapping Strings==\n");
		std::ifstream file(HookInfo.szStringSwapFile);

		CPPython::string line;
		int iSwapsAmount = 0;

		if (!file.is_open())
		{
			printfInfo("No %s, nothing to swap", HookInfo.szStringSwapFile);
			return 0;
		}

		while (std::getline(file, line))
		{
			CPPython::string stripped_line = line.strip();
			auto parts = stripped_line.split("->");

			if (parts.size() == 2)
			{
				CPPython::string a1 = parts[0].strip(" ");

				CPPython::string a2 = parts[1].strip(" ");
				HookMetadata::FSwapTable.insert(a1.c_str(), a2.c_str());
				std::cout << "Inserted: " << a1 << " -> " << a2 << std::endl;
				iSwapsAmount++;
			}
		}

		file.close();
		printfYellow("%d Strings swapped.\n", iSwapsAmount);
		return iSwapsAmount;
	}

	void* StringSwapName(void* name, void*)
	{
		if (!Features::IsActive(Features::Id::StringSwap))
			return nullptr;

		return HookMetadata::FSwapTable.get(((MK12UE::FName*)name)->ToStr());
	}

	bool RegisterSwaps()
	{
		StringSwaps();
		Events::AddHandler(Events::Id::NameSwap, (void*)StringSwapName, nullptr, Events::Priority::Default);
		return true;
	}
}
