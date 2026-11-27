#include "FloydTower.h"

#include <cstdio>
#include <utility>

// This file is a direct re-implementation of the PCG32 with the following disclaimer
// PCG32 XSH-RR 64/32 pseudorandom number generator.
// Based on Melissa O'Neill's PCG algorithm.
// Reference: https://www.pcg-random.org/
//
// Uses the standard PCG state transition, XSH-RR output
// permutation, and unbiased bounded random generation.
// Initialization uses a custom fixed stream increment.

namespace FloydTower {
	constexpr uint64_t	PCG_MULT			= 0x5851F42D4C957F2D;
	constexpr uint64_t	PCG_INC				= 0x280AF6FDEECF029F;
	constexpr int64_t	TICKS_PER_SECOND	= 10000000;
	constexpr int64_t	UNIX_EPOCH_TICKS	= 621355968000000000; // FDateTime @ epoch
	constexpr time_t	SECONDS_PER_DAY		= 86400;

	constexpr int		MIN_SLOT			= 4;
	constexpr int		SLOT_COUNT			= 6;
	constexpr time_t	DURATION			= 3600;

	static const int SlotSplines[SLOT_COUNT] = { 1, 2, 4, 5, 7, 8 };
	static const char* SlotNames[SLOT_COUNT] = {
		"C_1", "C_2", "C_4", "C_5", // invalid positions
		"C_7 (2nd from the right)", // <- valid position
		"C_8 (rightmost)", // <- valid position
	};

	static std::vector<TowerWindow> GameWindows;
	static bool gameWindowsReceived = false;

	struct Pcg32 {
		uint64_t state;

		explicit Pcg32(uint64_t seed) : state(PCG_MULT * (seed + PCG_INC) + PCG_INC) {}

		uint32_t Bounded(uint32_t bound)
		{
			if (!bound)
				return 0;

			uint32_t threshold = (0u - bound) % bound;

			while (true)
			{
				uint64_t old = state;
				state = PCG_INC + PCG_MULT * old;
				uint32_t xorShifted = (uint32_t)((old >> 27) ^ (old >> 45));
				uint32_t rot = (uint32_t)(old >> 59);
				uint32_t value = (xorShifted >> rot) | (xorShifted << ((0u - rot) & 31));
				if (value >= threshold)
					return value % bound;
			}
		}
	};

	TowerWindow DayWindow(uint32_t profileHash, time_t dayStart)
	{
		int64_t dayTicks = UNIX_EPOCH_TICKS + (int64_t)dayStart * TICKS_PER_SECOND;
		Pcg32 Rng((uint64_t)dayTicks ^ profileHash);

		int hours[24];

		for (int i = 0; i < 24; i++)
			hours[i] = i;

		for (int i = 0; i < 23; i++)
			std::swap(hours[i], hours[i + Rng.Bounded(24 - i)]);

		TowerWindow towerWindow;
		towerWindow.slot = MIN_SLOT + Rng.Bounded(SLOT_COUNT - MIN_SLOT);
		towerWindow.start = dayStart + hours[0] * 3600 + towerWindow.slot * 600;
		towerWindow.end = towerWindow.start + DURATION;
		return towerWindow;
	}

	TowerWindow GetWindow(uint32_t profileHash, time_t now)
	{
		time_t today = now - now % SECONDS_PER_DAY;

		std::vector<TowerWindow> windows;

		for (int day = -1; day <= 1; day++)
			windows.push_back(DayWindow(profileHash, today + day * SECONDS_PER_DAY));

		TowerWindow best;
		PickWindow(windows, now, best);
		return best;
	}

	void LogSchedule(uint32_t profileHash)
	{
		time_t now = time(nullptr);
		TowerWindow towerWindow = GetWindow(profileHash, now);
		LogWindow(towerWindow, now);
	}

	time_t TicksToUnix(int64_t ticks)
	{
		return (time_t)((ticks - UNIX_EPOCH_TICKS) / TICKS_PER_SECOND);
	}

	int SlotFromSplineName(const wchar_t* splineName)
	{
		if (!splineName)
			return -1;

		const wchar_t* suffix = wcsrchr(splineName, L'_');
		if (!suffix)
			return -1;

		int spline = _wtoi(suffix + 1);

		for (int i = 0; i < SLOT_COUNT; i++)
		{
			if (SlotSplines[i] == spline)
				return i;
		}

		return -1;
	}

	bool SetGameWindows(const std::vector<TowerWindow>& windows)
	{
		bool changed = !gameWindowsReceived || windows != GameWindows;
		GameWindows = windows;
		gameWindowsReceived = true;
		return changed;
	}

	bool HasGameWindows()
	{
		return gameWindowsReceived;
	}

	bool GetGameWindow(time_t now, TowerWindow& out)
	{
		return PickWindow(GameWindows, now, out);
	}

	Status Find(time_t now, uint32_t profileHash, bool fromGame, TowerWindow& out)
	{
		if (!fromGame)
		{
			if (!profileHash)
				return Status::NoSchedule;

			out = GetWindow(profileHash, now);
			return Status::Ready;
		}

		if (!HasGameWindows())
			return Status::NoSchedule;

		if (!GetGameWindow(now, out))
			return Status::NotUnlocked;

		return Status::Ready;
	}

	void LogGameSchedule()
	{
		time_t now = time(nullptr);

		TowerWindow towerWindow;
		if (GetGameWindow(now, towerWindow))
			LogWindow(towerWindow, now);
		else
			printf("Floyd Tower: Not in the game's schedule (Floyd not beaten yet, or the tower already showed up)\n");
	}

	bool PickWindow(const std::vector<TowerWindow>& windows, time_t now, TowerWindow& out)
	{
		bool found = false;

		for (size_t i = 0; i < windows.size(); i++)
		{
			if (windows[i].end > now && (!found || windows[i].start < out.start))
			{
				out = windows[i];
				found = true;
			}
		}

		return found;
	}

	void LogWindow(const TowerWindow& towerWindow, time_t now)
	{
		char when[32], duration[32];

		if (towerWindow.start <= now)
		{
			FormatLocalTime(towerWindow.end, when, sizeof(when));
			FormatDuration(towerWindow.end - now, duration, sizeof(duration));
			printf("Floyd Tower: Up now until %s, ends in %s. Slot %s\n", when, duration, SlotName(towerWindow.slot));
		}
		else
		{
			FormatLocalTime(towerWindow.start, when, sizeof(when));
			FormatDuration(towerWindow.start - now, duration, sizeof(duration));
			printf("Floyd Tower: Next at %s, in %s. Slot %s\n", when, duration, SlotName(towerWindow.slot));
		}
	}

	const char* SlotName(int slot)
	{
		if (slot < 0 || slot >= SLOT_COUNT)
			return "Unknown";

		return SlotNames[slot];
	}

	void FormatDuration(time_t seconds, char* buffer, size_t size)
	{
		long long minutes = (seconds + 59) / 60;

		if (minutes >= 60)
			snprintf(buffer, size, "%lldh %lldm", minutes / 60, minutes % 60);
		else
			snprintf(buffer, size, "%lldm", minutes);
	}

	void FormatLocalTime(time_t time, char* buffer, size_t size)
	{
		tm local;
		localtime_s(&local, &time);
		strftime(buffer, size, "%a %H:%M", &local);
	}
}
