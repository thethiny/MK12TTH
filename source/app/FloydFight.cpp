#include "../sdk/game/mkutils.h"

#include "../sdk/core/IniReader.h"
#include "../sdk/core/StateFile.h"
#include "../sdk/game/mk12.h"
#include "../sdk/patch/GamePatchManager.h"
#include "../sdk/settings/eSettingsManager.h"
#include "FloydFight.h"
#include "AppSettings.h"
#include <string>

namespace FloydFight {
	constexpr int		MAX_LEVEL		= 19;
	constexpr int		MAX_RETRIES		= 10;

	static std::vector<FloydFightOption> Levels;
	static std::vector<FloydFightOption> Retries;
	static std::vector<std::wstring> Labels;
	static std::vector<std::string> Values;
	static int level = GAME;
	static int retryChoice = GAME;

	static bool towerPending = false;

	static uint32_t* gameRetries = nullptr;
	static uint32_t gameRetriesOwn = 0;
	static bool retriesWritten = false;

	int ReadChoice(const char* key, const std::vector<FloydFightOption>& options)
	{
		CIniReader Ini((char*)StateFile::FileName());
		char* saved = Ini.ReadString((char*)StateFile::LIVE, (char*)key, (char*)options[GAME].szValue);

		int picked = GAME;

		for (int i = 0; i < (int)options.size(); i++)
		{
			if (!_stricmp(saved, options[i].szValue))
				picked = i;
		}

		delete[] saved;
		return picked;
	}

	void Build()
	{
		if (!Levels.empty())
			return;

		int most = MAX_LEVEL;
		if (MAX_RETRIES > most)
			most = MAX_RETRIES;

		Labels.reserve(most);
		Values.reserve(most);

		for (int i = 1; i <= most; i++)
		{
			Labels.push_back(std::to_wstring(i));
			Values.push_back(std::to_string(i));
		}

		FloydFightOption option = {};
		option.szLabel = L"GAME";
		option.szValue = "Game";
		Levels.push_back(option);

		for (int i = 0; i < MAX_LEVEL; i++)
		{
			option = {};
			option.szLabel = Labels[i].c_str();
			option.szValue = Values[i].c_str();
			Levels.push_back(option);
		}

		option = {};
		option.szLabel = L"GAME";
		option.szValue = "Game";
		Retries.push_back(option);

		option = {};
		option.szLabel = L"NONE";
		option.szValue = "0";
		Retries.push_back(option);

		for (int i = 0; i < MAX_RETRIES; i++)
		{
			option = {};
			option.szLabel = Labels[i].c_str();
			option.szValue = Values[i].c_str();
			Retries.push_back(option);
		}

		option = {};
		option.szLabel = L"99";
		option.szValue = "99";
		Retries.push_back(option);

		level = ReadChoice(LEVEL_KEY, Levels);
		retryChoice = ReadChoice(RETRIES_KEY, Retries);
	}

	const std::vector<FloydFightOption>& LevelOptions()
	{
		Build();
		return Levels;
	}

	const std::vector<FloydFightOption>& RetryOptions()
	{
		Build();
		return Retries;
	}

	int PickedLevel()
	{
		Build();
		return level;
	}

	int PickedRetries()
	{
		Build();
		return retryChoice;
	}

	void Save(const char* key, const char* value)
	{
		CIniReader Ini((char*)StateFile::FileName());
		Ini.WriteString((char*)StateFile::LIVE, (char*)key, (char*)value);
	}

	void ApplyRetries()
	{
		if (!gameRetries)
			return;

		if (retryChoice == GAME)
		{
			if (retriesWritten)
				GamePatcher->WriteData(gameRetries, &gameRetriesOwn, sizeof(gameRetriesOwn), "FloydRetries");

			retriesWritten = false;
			return;
		}

		if (!retriesWritten)
			gameRetriesOwn = *gameRetries;

		retriesWritten = true;

		uint32_t picked = (uint32_t)atoi(Retries[retryChoice].szValue);
		GamePatcher->WriteData(gameRetries, &picked, sizeof(picked), "FloydRetries");
	}

	void PickLevel(int index)
	{
		Build();

		if (index < 0 || index >= (int)Levels.size())
			return;

		level = index;
		Save(LEVEL_KEY, Levels[index].szValue);
	}

	void PickRetries(int index)
	{
		Build();

		if (index < 0 || index >= (int)Retries.size())
			return;

		retryChoice = index;
		Save(RETRIES_KEY, Retries[index].szValue);
		ApplyRetries();
	}

	bool IsReady()
	{
		return gameRetries != nullptr;
	}

	void SetRetryLimit(uint32_t* limit)
	{
		Build();
		gameRetries = limit;
		ApplyRetries();
	}

	void SpawnTower()
	{
		towerPending = true;
	}

	bool MoveTowerSlot(int64_t nowTicks, int64_t gameStart, int64_t gameEnd, int64_t& start, int64_t& end)
	{
		if (!towerPending || gameEnd <= gameStart)
			return false;

		towerPending = false;
		start = nowTicks;
		end = nowTicks + (gameEnd - gameStart);

		if (SettingsMgr->ShouldLogFloyd())
			printf("Floyd Fight: the Floyd Tower slot moved to now\n");

		return true;
	}

	bool OverrideLevel(uint8_t gameLevel, uint8_t& out)
	{
		Build();

		if (level == GAME)
			return false;

		ApplyRetries();
		out = (uint8_t)atoi(Levels[level].szValue);

		if (SettingsMgr->ShouldLogFloyd())
			printf("Floyd Fight: the game picked level %d, Floyd fights at level %d\n", gameLevel, out);

		return true;
	}

	uint8_t* __fastcall FloydSetLevelProxy(uint8_t* AI, uint8_t gameLevel)
	{
		uint8_t ours = 0;
		if (!OverrideLevel(gameLevel, ours))
			return MK12::FloydSetLevel(AI, gameLevel);

		return MK12::FloydSetLevel(AI, ours);
	}

	bool Hook()
	{
		printf("\n==FloydFightHooks==\n");
		int hooked = GamePatcher->ProxyByPattern(AppSettingsMgr->pFloydLevel, "FloydLevel", 11,
			FloydSetLevelProxy, &MK12::FloydSetLevel, PATCH_CALL);
		hooked += GamePatcher->ProxyByPattern(AppSettingsMgr->pFloydLevelSession, "FloydLevelSession", 11,
			FloydSetLevelProxy, &MK12::FloydSetLevel, PATCH_CALL);
		if (hooked < 2)
		{
			printfError("[Floyd Fight]::Floyd's level hooks not found");
			return false;
		}

		uint64_t patAddr = GamePatcher->ResolvePattern(AppSettingsMgr->pFloydRetries, "FloydRetries");

		uint8_t* getter = nullptr;

		if (patAddr)
		{
			void** vTable = (void**)ProcessPatch::ResolveDestination(patAddr + 0x16, 3, 7, 4);
			if (vTable)
				getter = (uint8_t*)vTable[7];
		}

		if (!getter || getter[0] != 0x8B || getter[1] != 0x05 || getter[6] != 0xC3)
		{
			printfError("[Floyd Fight]::the retry limit wasn't found");
			return false;
		}

		SetRetryLimit((uint32_t*)ProcessPatch::ResolveDestination((uint64_t)getter, 2, 6, 4));
		printfSuccess("Floyd Fight On");
		return true;
	}
}
