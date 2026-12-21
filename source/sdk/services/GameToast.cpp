#include "sdk/game/mkutils.h"
#include "GameToast.h"

#include "sdk/game/mk12.h"
#include "sdk/settings/eSettingsManager.h"
#include "GameState.h"
#include <map>
#include <cstring>

namespace GameToast {
	constexpr uint8_t TOAST_PRIORITY = 2;

	struct ToastRequest {
		GameMessageBox::MessageText	title;
		GameMessageBox::MessageText	subtitle;
		AcceptCallback*				onAccept;
	};

	static SRWLOCK								QueueLock	= SRWLOCK_INIT;
	static std::vector<ToastRequest>			Queue;
	static std::vector<uint64_t>				Accepted;
	static std::map<uint64_t, AcceptCallback*>	Actions;
	static uint64_t								nextId		= 1;

	struct FToastDelegate {
		void**		VTable;
		uint64_t	Unused;
		uint64_t	Handle;
		uint64_t	Id;
	};
	constexpr int32_t DELEGATE_SLOTS = sizeof(FToastDelegate) / 16;

	void Accept(uint64_t id)
	{
		AcquireSRWLockExclusive(&QueueLock);
		Accepted.push_back(id);
		ReleaseSRWLockExclusive(&QueueLock);
	}

	void __fastcall DelegateDestroy(FToastDelegate*, int32_t) {}
	void* __fastcall DelegateNull(FToastDelegate*)
	{
		return nullptr;
	}
	bool __fastcall DelegateFalse(FToastDelegate*)
	{
		return false;
	}
	bool __fastcall DelegateTrue(FToastDelegate*)
	{
		return true;
	}
	uint64_t* __fastcall DelegateHandle(FToastDelegate* self, uint64_t* out)
	{
		*out = self->Handle;
		return out;
	}
	void __fastcall DelegateExecute(FToastDelegate* self)
	{
		Accept(self->Id);
	}
	bool __fastcall DelegateExecuteIfSafe(FToastDelegate* self)
	{
		Accept(self->Id);
		return true;
	}

	void __fastcall DelegateCopy(FToastDelegate* self, MK12::FMenuEntryCallback* destination)
	{
		if (destination->bAllocated && destination->Instance)
			(*(void(__fastcall**)(void*, int32_t)) * (void***)destination->Instance)(destination->Instance, 0);

		if (destination->bAllocated != DELEGATE_SLOTS)
		{
			destination->Instance = MK12::Realloc(destination->Instance, sizeof(FToastDelegate), 0);
			destination->bAllocated = DELEGATE_SLOTS;
		}

		memcpy(destination->Instance, self, sizeof(FToastDelegate));
	}

	static void* DelegateVTable[] = {
		(void*)DelegateDestroy, (void*)DelegateNull, (void*)DelegateNull, (void*)DelegateNull, (void*)DelegateFalse,
		(void*)DelegateFalse, (void*)DelegateTrue, (void*)DelegateHandle, (void*)DelegateCopy, (void*)DelegateExecute,
		(void*)DelegateExecuteIfSafe
	};

	MK12::FMenuEntryCallback MakeDelegate(uint64_t id)
	{
		MK12::FMenuEntryCallback callback;

		FToastDelegate* delegate = (FToastDelegate*)MK12::Realloc(nullptr, sizeof(FToastDelegate), 0);
		if (!delegate)
			return callback;

		delegate->VTable = DelegateVTable;
		delegate->Unused = 0;
		delegate->Handle = id;
		delegate->Id = id;
		callback.Instance = delegate;
		callback.bAllocated = DELEGATE_SLOTS;
		return callback;
	}

	bool IsReady()
	{
		return MK12::ToastDriver && MK12::ToastEnqueue && MK12::TextFromString;
	}

	bool IsUp()
	{
		return IsReady() && GameState::CanShowUI() && MK12::ToastDriver();
	}

	void Show(const GameMessageBox::MessageText& title, const GameMessageBox::MessageText& subtitle, AcceptCallback* onAccept)
	{
		if (!IsReady())
			return;

		ToastRequest req = {};
		req.title = title;
		req.subtitle = subtitle;
		req.onAccept = onAccept;
		AcquireSRWLockExclusive(&QueueLock);
		Queue.push_back(req);
		ReleaseSRWLockExclusive(&QueueLock);
	}

	void Tick()
	{
		if (!IsReady())
			return;

		std::vector<uint64_t> pressed;
		AcquireSRWLockExclusive(&QueueLock);
		pressed.swap(Accepted);
		ReleaseSRWLockExclusive(&QueueLock);

		for (size_t i = 0; i < pressed.size(); i++)
		{
			if (!Actions.count(pressed[i]))
				continue;

			AcceptCallback* run = Actions[pressed[i]];
			Actions.erase(pressed[i]);
			run();
		}

		if (!GameState::CanShowUI())
			return;

		void* driver = MK12::ToastDriver();
		if (!driver)
			return;

		std::vector<ToastRequest> ready;
		AcquireSRWLockExclusive(&QueueLock);
		ready.swap(Queue);
		ReleaseSRWLockExclusive(&QueueLock);

		for (size_t i = 0; i < ready.size(); i++)
		{
			const ToastRequest& req = ready[i];
			MK12UE::FText title = GameMessageBox::ToGameText(req.title);
			MK12UE::FText subtitle = GameMessageBox::ToGameText(req.subtitle);
			MK12::FMenuEntryCallback onAccept, noCallbackB, noCallbackC;
			bool hasAction = req.onAccept && MK12::Realloc;
			int32_t duration = DefaultDuration;
			if (hasAction)
			{
				uint64_t id = nextId++;
				Actions[id] = req.onAccept;
				onAccept = MakeDelegate(id);
				duration = ActionDuration;

				if (SettingsMgr->ShouldLog(Log::Debug))
					printf("Game Toast: Shown with ACCEPT and DECLINE\n");
			}

			MK12::ToastEnqueue(driver, &title, &subtitle, hasAction, duration, TOAST_PRIORITY, &onAccept, &noCallbackB, &noCallbackC);
		}
	}
}
