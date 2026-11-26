#include "mkutils.h"

#include "../IniReader.h"
#include "StateFile.h"
#include "FloydFight.h"
#include "eSettingsManager.h"
#include <string>

namespace FloydFight {
	constexpr int		MAX_LEVEL		= 19;
	constexpr int		MAX_RETRIES		= 10;

	static std::vector<Option> Levels;
	static std::vector<Option> Retries;
	static std::vector<std::wstring> Labels;
	static std::vector<std::string> Values;
	static int Level = GAME;
	static int RetryChoice = GAME;

	static bool bTowerPending = false;

	static uint32_t* GameRetries = nullptr;
	static uint32_t GameRetriesOwn = 0;
	static bool bRetriesWritten = false;

	int ReadChoice(const char* Key, const std::vector<Option>& Options)
	{
		CIniReader ini((char*)StateFile::FileName());
		char* Saved = ini.ReadString((char*)StateFile::LIVE, (char*)Key, (char*)Options[GAME].Value);

		int Picked = GAME;

		for (int i = 0; i < (int)Options.size(); i++)
		{
			if (!_stricmp(Saved, Options[i].Value))
				Picked = i;
		}

		delete[] Saved;
		return Picked;
	}

	void Build()
	{
		if (!Levels.empty())
			return;

		int Most = MAX_LEVEL > MAX_RETRIES ? MAX_LEVEL : MAX_RETRIES;
		Labels.reserve(Most);
		Values.reserve(Most);

		for (int i = 1; i <= Most; i++)
		{
			Labels.push_back(std::to_wstring(i));
			Values.push_back(std::to_string(i));
		}

		Levels.push_back({ L"GAME", "Game" });

		for (int i = 0; i < MAX_LEVEL; i++)
			Levels.push_back({ Labels[i].c_str(), Values[i].c_str() });

		Retries.push_back({ L"GAME", "Game" });
		Retries.push_back({ L"NONE", "0" });

		for (int i = 0; i < MAX_RETRIES; i++)
			Retries.push_back({ Labels[i].c_str(), Values[i].c_str() });

		Retries.push_back({ L"99", "99" });

		Level = ReadChoice(LEVEL_KEY, Levels);
		RetryChoice = ReadChoice(RETRIES_KEY, Retries);
	}

	const std::vector<Option>& LevelOptions()
	{
		Build();
		return Levels;
	}

	const std::vector<Option>& RetryOptions()
	{
		Build();
		return Retries;
	}

	int PickedLevel()
	{
		Build();
		return Level;
	}

	int PickedRetries()
	{
		Build();
		return RetryChoice;
	}

	void Save(const char* Key, const char* Value)
	{
		CIniReader ini((char*)StateFile::FileName());
		ini.WriteString((char*)StateFile::LIVE, (char*)Key, (char*)Value);
	}

	void ApplyRetries()
	{
		if (!GameRetries)
			return;

		if (RetryChoice == GAME)
		{
			if (bRetriesWritten)
				*GameRetries = GameRetriesOwn;

			bRetriesWritten = false;
			return;
		}

		if (!bRetriesWritten)
			GameRetriesOwn = *GameRetries;

		bRetriesWritten = true;
		*GameRetries = (uint32_t)atoi(Retries[RetryChoice].Value);
	}

	void PickLevel(int Index)
	{
		Build();

		if (Index < 0 || Index >= (int)Levels.size())
			return;

		Level = Index;
		Save(LEVEL_KEY, Levels[Index].Value);
	}

	void PickRetries(int Index)
	{
		Build();

		if (Index < 0 || Index >= (int)Retries.size())
			return;

		RetryChoice = Index;
		Save(RETRIES_KEY, Retries[Index].Value);
		ApplyRetries();
	}

	bool IsReady()
	{
		return GameRetries != nullptr;
	}

	void SetRetryLimit(uint32_t* Limit)
	{
		Build();
		GameRetries = Limit;
		ApplyRetries();
	}

	void SpawnTower()
	{
		bTowerPending = true;
	}

	bool MoveTowerSlot(int64_t NowTicks, int64_t GameStart, int64_t GameEnd, int64_t& Start, int64_t& End)
	{
		if (!bTowerPending || GameEnd <= GameStart)
			return false;

		bTowerPending = false;
		Start = NowTicks;
		End = NowTicks + (GameEnd - GameStart);

		if (SettingsMgr->ShouldLogFloyd())
			printf("Floyd Fight: the Floyd Tower slot moved to now\n");

		return true;
	}

	bool OverrideLevel(uint8_t GameLevel, uint8_t& Out)
	{
		Build();

		if (Level == GAME)
			return false;

		ApplyRetries();
		Out = (uint8_t)atoi(Levels[Level].Value);

		if (SettingsMgr->ShouldLogFloyd())
			printf("Floyd Fight: the game picked level %d, Floyd fights at level %d\n", GameLevel, Out);

		return true;
	}
}
