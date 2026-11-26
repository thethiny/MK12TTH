#pragma once
#include <ctime>
#include <cstdint>

namespace FloydTowerAlert {
	// Floyd profile stats renamed
	enum class Stat {
		Stat9001,
		Encounters,
		ChallengesDone,
		LastBattle,
		Victories,
		MatchesSinceSeen,
		FatalityTracker,
		AnimalityTracker,
		ShaolinMonks,
		DoorBuster,
		Chapter15,
		TowersPoints,
		QuestsDone,
		Count
	};
	struct FloydStats {
		bool		bRead = false;
		time_t		ReadAt = 0;
		uint64_t	Values[(size_t)Stat::Count] = {};
	};
	const FloydStats& LastStats();
	bool IsChallengeDone(const FloydStats& Stats, uint8_t Challenge);

	enum class SummonResult {
		Summoned,
		AlreadyDone,
		NotAvailable,
		NoProfile
	};
	bool CanSummon();
	SummonResult Summon();

	// Game thread
	void OnTowersEntered(void* TacoSchedule);
	void Refresh();
	void Tick();
}
