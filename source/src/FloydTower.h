#pragma once
#include <ctime>
#include <vector>
#include <cstdint>

// Internally called Taco Tower
namespace FloydTower {
	struct TowerWindow {
		time_t	start	= 0;
		time_t	end		= 0;
		int		slot	= 0;

		bool operator==(const TowerWindow& Other) const { return start == Other.start && end == Other.end && slot == Other.slot; }
	};

	// Calculated mode
	TowerWindow	GetWindow(uint32_t profileHash, time_t now);
	void		LogSchedule(uint32_t profileHash);

	// Game mode
	time_t		TicksToUnix(int64_t ticks);
	int			SlotFromSplineName(const wchar_t* splineName);
	bool		SetGameWindows(const std::vector<TowerWindow>& windows);
	bool		HasGameWindows();
	bool		GetGameWindow(time_t now, TowerWindow& out);
	void		LogGameSchedule();

	enum class Status {
		Ready,
		NoSchedule,
		NotUnlocked,
	};
	Status		Find(time_t now, uint32_t profileHash, bool fromGame, TowerWindow& out);

	constexpr int CHALLENGE_COUNT = 37;

	// Shared
	bool		PickWindow(const std::vector<TowerWindow>& windows, time_t now, TowerWindow& out);
	void		LogWindow(const TowerWindow& towerWindow, time_t now);
	const char*	SlotName(int slot);
	void		FormatDuration(time_t seconds, char* buffer, size_t size);
	void		FormatLocalTime(time_t time, char* buffer, size_t size);
}
