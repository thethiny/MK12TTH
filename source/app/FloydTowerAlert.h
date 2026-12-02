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
		bool		isRead = false;
		time_t		readAt = 0;
		uint64_t	values[(size_t)Stat::Count] = {};
	};
	const FloydStats* LastStats();
	bool IsChallengeDone(const FloydStats& stats, uint8_t challenge);

	enum class SummonResult {
		Summoned,
		AlreadyDone,
		NotAvailable,
		NoProfile
	};
	bool CanSummon();
	SummonResult Summon();

	// Game thread
	void OnTowersEntered(void* tacoSchedule);
	void Refresh();
	void Tick();
	bool Hook();
}
