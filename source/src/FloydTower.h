#pragma once
#include <ctime>
#include <vector>
#include <cstdint>

// Internally called Taco Tower
namespace FloydTower {
	struct Window {
		time_t	Start	= 0;
		time_t	End		= 0;
		int		Slot	= 0;

		bool operator==(const Window& Other) const { return Start == Other.Start && End == Other.End && Slot == Other.Slot; }
	};

	// Calculated mode
	Window		GetWindow(uint32_t ProfileHash, time_t Now);
	void		LogSchedule(uint32_t ProfileHash);

	// Game mode
	time_t		TicksToUnix(int64_t Ticks);
	int			SlotFromSplineName(const wchar_t* SplineName);
	bool		SetGameWindows(const std::vector<Window>& Windows);
	bool		HasGameWindows();
	bool		GetGameWindow(time_t Now, Window& Out);
	void		LogGameSchedule();

	enum class Status {
		Ready,
		NoSchedule,
		NotUnlocked,
	};
	Status		Find(time_t Now, uint32_t ProfileHash, bool bFromGame, Window& Out);

	constexpr int CHALLENGE_COUNT = 37;

	// Shared
	bool		PickWindow(const std::vector<Window>& Windows, time_t Now, Window& Out);
	void		LogWindow(const Window& window, time_t Now);
	const char*	SlotName(int Slot);
	void		FormatDuration(time_t Seconds, char* Buffer, size_t Size);
	void		FormatLocalTime(time_t Time, char* Buffer, size_t Size);
}
