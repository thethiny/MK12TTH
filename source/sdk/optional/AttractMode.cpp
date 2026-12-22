#include "sdk/game/mkutils.h"
#include "AttractMode.h"

#include "sdk/core/Events.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"
#include <Windows.h>
#include <climits>
#include <cstdlib>
#include <cstring>

namespace AttractMode {
	constexpr int32_t FRAMES_PER_SECOND = 60;

	static uint32_t*		limit			= nullptr;
	static volatile int32_t	seconds			= GameSeconds;
	static volatile LONG	shouldRestart	= 0;

	namespace Title {
		constexpr const char*	SCRIPT_NAME		= "Attract.mko";
		constexpr int32_t		MAX_CONSTANTS	= 0x10000;

		static bool						bReady			= false;
		static uint32_t					ScriptHash		= 0;
		static MK12::FScriptRecord*		Record			= nullptr;
		static MK12::FScriptConstant*	Data			= nullptr;
		static int32_t					Index			= -1;
		static int64_t					Lead			= 0; // time left until attract
		static int64_t					WrittenWait		= 0;
		static int64_t					WrittenReady	= 0;
		static int32_t					WrittenSeconds	= -1;
		static int32_t					RetryIn			= 0;

		bool IsNumber(const MK12::FScriptConstant* constant)
		{
			return constant->Kind != MK12::SCRIPT_CONSTANT_REFERENCE;
		}

		bool IsGameWait(const MK12::FScriptConstant* at)
		{
			return IsNumber(&at[0]) && at[0].Value == GameSeconds * FRAMES_PER_SECOND
				&& IsNumber(&at[1]) && at[1].Value == 1
				&& IsNumber(&at[2]) && at[2].Value > 0 && at[2].Value < at[0].Value;
		}

		int32_t FindWait(const MK12UE::TArray<MK12::FScriptConstant>* list)
		{
			if (!list->Data || list->ElementsCount < 3 || list->ElementsCount > list->Size || list->Size > MAX_CONSTANTS)
				return -1;

			int32_t found = -1;

			for (int32_t i = 0; i + 2 < list->ElementsCount; i++)
			{
				if (!IsGameWait(list->Data + i))
					continue;

				if (found != -1)
					return -1;

				found = i;
			}

			return found;
		}

		bool StillOurs(const MK12UE::TArray<MK12::FScriptConstant>* list)
		{
			if (list->Data != Data || Index < 0 || Index + 2 >= list->ElementsCount)
				return false;

			return Data[Index].Value == WrittenWait && Data[Index + 2].Value == WrittenReady;
		}

		void Write(int32_t delay)
		{
			int64_t wait = INT_MAX;
			int64_t ready = INT_MAX;
			if (delay != Never)
			{
				wait = (int64_t)delay * FRAMES_PER_SECOND;
				ready = 0;
				if (wait > Lead)
					ready = wait - Lead;
			}

			GamePatcher->WriteTransient(&Data[Index].Value, &wait, sizeof(wait), "AttractTitleWait"); // Data[Index] into the mko stores the wait time at 30 fps
			GamePatcher->WriteTransient(&Data[Index + 2].Value, &ready, sizeof(ready), "AttractTitleReady");
			WrittenWait = wait;
			WrittenReady = ready;
			WrittenSeconds = delay;

			if (SettingsMgr->ShouldLog(Log::Debug))
			{
				if (delay == Never)
					printf("Attract Mode: Disable attract mode on the title screen\n");
				else
					printf("Attract Mode: Attract mode enabled after %ds of inactivity\n", delay);
			}
		}

		void LogList(const MK12::FScriptRecord* loaded, const MK12UE::TArray<MK12::FScriptConstant>* list)
		{
			if (!SettingsMgr->ShouldLogDev())
				return;

			printf("Attract Mode: script at %p, constants %p, %d of %d\n", loaded, list->Data, list->ElementsCount, list->Size);
			const uint64_t* raw = (const uint64_t*)loaded;

			for (int32_t i = 0xA0 / 8; i < 0x100 / 8; i++)
				printf("  +0x%02X %016llX\n", i * 8, (unsigned long long)raw[i]);

			if (!list->Data || list->ElementsCount <= 0 || list->ElementsCount > MAX_CONSTANTS)
				return;

			for (int32_t i = 0; i < list->ElementsCount && i < 64; i++)
				printf("  [%d] %lld kind 0x%X\n", i, (long long)list->Data[i].Value, list->Data[i].Kind);
		}

		void Tick()
		{
			MK12::FScriptRecord* loaded = MK12::FindScript(ScriptHash);
			if (!loaded)
			{
				Record = nullptr;
				return;
			}

			const MK12UE::TArray<MK12::FScriptConstant>* list = &loaded->Constants;

			int32_t delay = seconds;

			if (loaded == Record && StillOurs(list))
			{
				if (delay != WrittenSeconds)
					Write(delay);

				return;
			}

			bool isSame = loaded == Record && Index == -1 && list->Data == Data;
			if (isSame && --RetryIn > 0)
				return;

			RetryIn = 30;

			bool isFirstLook = !isSame;
			Record = loaded;
			Data = list->Data;
			Index = FindWait(list);
			if (Index == -1)
			{
				if (isFirstLook)
				{
					if (SettingsMgr->ShouldLog(Log::Debug))
						printf("Attract Mode: the title screen's timer isn't in the attract script yet, looking again\n");

					LogList(loaded, list);
				}

				return;
			}

			Lead = Data[Index].Value - Data[Index + 2].Value;
			Write(delay);
		}
	}

	bool WriteLimit(uint32_t frames)
	{
		if (!limit)
			return false;

		return GamePatcher->WriteCode((uint64_t)limit, &frames, sizeof(frames), "AttractModeLimit");
	}

	bool Init(uint64_t limitAddress)
	{
		limit = (uint32_t*)limitAddress;
		if (!limit || *limit != GameSeconds * FRAMES_PER_SECOND)
		{
			limit = nullptr;
			return false;
		}

		return true;
	}

	bool IsReady()
	{
		return limit != nullptr;
	}

	void InitTitle()
	{
		Title::ScriptHash = MK12::ScriptNameHash(Title::SCRIPT_NAME);
		Title::bReady = MK12::FindScript != nullptr;
	}

	bool IsTitleReady()
	{
		return Title::bReady;
	}

	int32_t FromIni(const char* value)
	{
		if (!value || !*value || !_stricmp(value, "Game"))
			return GameSeconds;

		if (!_stricmp(value, "Never"))
			return Never;

		int32_t parsed = atoi(value);
		if (parsed <= 0)
			return GameSeconds;

		return parsed;
	}

	int32_t Delay()
	{
		return seconds;
	}

	void SetDelay(int32_t newSeconds)
	{
		if (!IsReady() || newSeconds < 0)
			return;

		if (newSeconds != Never && !WriteLimit((uint32_t)newSeconds * FRAMES_PER_SECOND))
			return;

		seconds = newSeconds;
		InterlockedExchange(&shouldRestart, 1);
	}

	bool ShouldRestartTimer()
	{
		return seconds == Never || InterlockedExchange(&shouldRestart, 0);
	}

	void Tick()
	{
		if (IsReady() && Title::bReady)
			Title::Tick();
	}

	bool __fastcall AttractModeIdleProxy(void* modeManager, void* modeClass)
	{
		if (ShouldRestartTimer())
			return false;

		return MK12::IsModeOnTop(modeManager, modeClass);
	}

	void AttractModeTick(void*)
	{
		Tick();
	}

	bool Hook()
	{
		printf("\n==AttractModeHooks==\n");
		Events::AddHandler(Events::Id::FrameTick, (void*)AttractModeTick, nullptr, Events::Priority::AttractMode);
		uint64_t limitAt = GamePatcher->ResolvePattern(PatternsMgr->pAttractModeLimit, "AttractModeLimit");
		bool isHooked = limitAt && Init(limitAt + 14)
		               && GamePatcher->ProxyByPattern(PatternsMgr->pAttractModeIdle, "AttractModeIdle", 6,
				AttractModeIdleProxy, &MK12::IsModeOnTop, PATCH_CALL);
		if (!isHooked)
		{
			printfError("Attract Mode Switch not working!");
			return false;
		}

		uint64_t findAt = GamePatcher->ResolvePattern(PatternsMgr->pFindScript, "FindScript");
		if (findAt && *(uint8_t*)(findAt + 14) == 0xE8)
			MK12::FindScript = (MK12::FindScriptType*)ProcessPatch::ResolveDestination(findAt + 14);

		InitTitle();

		SetDelay(FromIni(SettingsMgr->szAttractModeDelay.c_str()));

		if (IsTitleReady())
			printfSuccess("Attract Mode Switch On");
		else
			printfWarning("Attract Mode Switch On for the main menu only, the title screen keeps the default");

		return true;
	}
}
