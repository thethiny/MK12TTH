#include "sdk/game/mkutils.h"
#include "GameMessageBox.h"

#include "sdk/core/Events.h"
#include "sdk/core/HookInfo.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"
#include "Text.h"
#include "Input.h"
#include "GameState.h"
#include "GameToast.h"
#include <cstdio>

// Code re-used from MVSI's messagebox implementation. The entire project was kicked off by that finding.
namespace GameMessageBox {
	constexpr char MESSAGE_BOX_STYLE = 2;
	static const int32_t ButtonInputs[MaxButtons] = { MK12::MessageBoxInput::Confirm, MK12::MessageBoxInput::Alt, MK12::MessageBoxInput::Back };

	enum class Phase {
		Queued,
		Showing,
		Done
	};

	struct PhaseMove {
		Phase from;
		Phase to;
	};
	static const PhaseMove AllowedMoves[] = {
		{ Phase::Queued,	Phase::Showing },
		{ Phase::Queued,	Phase::Done },
		{ Phase::Showing,	Phase::Done },
	};

	struct MessageBoxRequest {
		MessageText					body;
		MessageText					title;
		std::vector<MessageText>	buttons;
		CloseCallback*				onClose		= nullptr;
		AnswerCallback*				onAnswer	= nullptr;
		PickCallback*				onPick		= nullptr;
		Handle						id			= NoHandle;
		bool						pausesGame	= false;
		Phase						state		= Phase::Queued;
		MK12::UIMessageBox*			lpBox		= nullptr;
		void*						lpPlayer	= nullptr;
	};

	struct PendingCallback {
		CloseCallback*		onClose;
		AnswerCallback*		onAnswer;
		PickCallback*		onPick;
		int					picked;
	};

	static SRWLOCK				QueueLock			= SRWLOCK_INIT;
	static std::vector<MessageBoxRequest*> Queue;
	static std::vector<Handle>	DismissRequests;
	static MessageBoxRequest*	current				= nullptr;
	static volatile LONG		closeAllRequested	= 0;
	static volatile LONG		dismissRequested	= 0;
	static volatile LONG		pendingCount		= 0;
	static volatile LONG64		lastHandle			= 0;
	static volatile bool		isTakingInput		= false;
	static uint32_t				keptPresses			= 0;

	bool Advance(MessageBoxRequest& req, Phase to)
	{
		for (size_t i = 0; i < _countof(AllowedMoves); i++)
		{
			if (AllowedMoves[i].from == req.state && AllowedMoves[i].to == to)
			{
				req.state = to;
				return true;
			}
		}

		printfError("GameMessageBox: Refused move %d -> %d", (int)req.state, (int)to);
		return false;
	}

	MessageText MessageText::Plain(const std::string& utf8)
	{
		MessageText messageText;

		int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), nullptr, 0);
		messageText.szValue.resize(size);
		if (size > 0)
			MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), &messageText.szValue[0], size);

		return messageText;
	}

	MessageText MessageText::Key(const wchar_t* Namespace, const wchar_t* key)
	{
		MessageText messageText;
		if (Namespace)
			messageText.szNamespace = Namespace;

		if (key)
			messageText.szValue = key;

		return messageText;
	}

	namespace Labels {
		MessageText OK()
		{
			return MessageText::Key(L"MessageBox", L"OK");
		}
		MessageText Yes()
		{
			return MessageText::Key(L"MessageBox", L"Yes");
		}
		MessageText No()
		{
			return MessageText::Key(L"MessageBox", L"No");
		}
		MessageText Cancel()
		{
			return MessageText::Key(L"MessageBox", L"CancelUC");
		}
		MessageText Confirm()
		{
			return MessageText::Key(L"MessageBox", L"ConfirmUC");
		}
		MessageText Back()
		{
			return MessageText::Key(L"MessageBox", L"Back");
		}
	}

	bool IsReady()
	{
		return MK12::TextFromString && MK12::FindText && MK12::MessageBoxConstruct && MK12::MessageBoxAddButton
			&& MK12::MessageBoxShow && MK12::MessageBoxClose && MK12::MessageBoxDestruct;
	}

	Handle Enqueue(MessageBoxRequest* req)
	{
		if (!IsReady())
		{
			delete req;
			return NoHandle;
		}

		if (req->buttons.size() > MaxButtons)
		{
			printfError("GameMessageBox: Up to %d buttons, got %zu", MaxButtons, req->buttons.size());
			delete req;
			return NoHandle;
		}

		req->id = (Handle)InterlockedIncrement64(&lastHandle);
		Handle id = req->id;

		AcquireSRWLockExclusive(&QueueLock);
		Queue.push_back(req);
		InterlockedIncrement(&pendingCount);
		ReleaseSRWLockExclusive(&QueueLock);
		return id;
	}

	MessageBoxRequest* NewRequest(const MessageText& body, const MessageText& title, bool pausesGame)
	{
		MessageBoxRequest* req = new MessageBoxRequest;
		req->body = body;
		req->title = title;
		req->pausesGame = pausesGame;
		return req;
	}

	Handle Confirm(const MessageText& body, CloseCallback* onClose, const MessageText& title, bool pausesGame)
	{
		MessageBoxRequest* req = NewRequest(body, title, pausesGame);
		req->buttons.push_back(Labels::OK());
		req->onClose = onClose;
		return Enqueue(req);
	}

	Handle Ask(const MessageText& body, AnswerCallback* onAnswer, const MessageText& title, const MessageText& yes, const MessageText& no, bool pausesGame)
	{
		MessageBoxRequest* req = NewRequest(body, title, pausesGame);
		req->buttons.push_back(yes);
		req->buttons.push_back(no);
		req->onAnswer = onAnswer;
		return Enqueue(req);
	}

	Handle Choose(const MessageText& body, const std::vector<MessageText>& buttons, PickCallback* onPick, const MessageText& title, bool pausesGame)
	{
		if (buttons.empty())
		{
			printfError("GameMessageBox: Choose needs at least 1 button, use Notice for none");
			return NoHandle;
		}

		MessageBoxRequest* req = NewRequest(body, title, pausesGame);
		req->buttons = buttons;
		req->onPick = onPick;
		return Enqueue(req);
	}

	Handle Notice(const MessageText& body, const MessageText& title, bool pausesGame)
	{
		return Enqueue(NewRequest(body, title, pausesGame));
	}

	void Dismiss(Handle box)
	{
		if (box == NoHandle)
			return;

		AcquireSRWLockExclusive(&QueueLock);
		DismissRequests.push_back(box);
		InterlockedExchange(&dismissRequested, 1);
		ReleaseSRWLockExclusive(&QueueLock);
	}

	size_t Pending()
	{
		return (size_t)pendingCount;
	}

	bool IsTakingInput()
	{
		return isTakingInput;
	}

	bool IsOwnButton(const MK12UE::FString* id)
	{
		return id && id->Data && !wcscmp(id->Data, HookInfo.szButtonId);
	}

	void OnInputUpdate(MK12::FPlayerInput* input)
	{
		if (!isTakingInput || !input || !current)
			return;

		uint32_t newPresses = input->Down & ~input->Previous;

		if (input == current->lpPlayer && current->lpBox->InputDelay <= 0)
			keptPresses |= newPresses;

		input->Previous |= input->Down;
	}

	bool TakePress(int32_t input)
	{
		if (!(keptPresses & (uint32_t)input))
			return false;

		keptPresses &= ~(uint32_t)input;
		return true;
	}

	void* MenuPlayer()
	{
		if (!MK12::GetLocalPlayerInfo || !MK12::LocalPlayerInfoPlayerOffset)
			return nullptr;

		uint8_t* info = (uint8_t*)MK12::GetLocalPlayerInfo(0);
		if (!info)
			return nullptr;

		return *(void**)(info + MK12::LocalPlayerInfoPlayerOffset);
	}

	void CloseAll()
	{
		InterlockedExchange(&closeAllRequested, 1);
	}

	MK12UE::FText ToGameText(const MessageText& messageText)
	{
		MK12UE::FText out;

		if (!messageText.szNamespace.empty())
		{
			Text::GameFindText(&out, messageText.szNamespace.c_str(), messageText.szValue.c_str());
			return out;
		}

		int32_t count = (int32_t)messageText.szValue.size() + 1;
		MK12UE::FString string = { (wchar_t*)messageText.szValue.c_str(), count, count };
		MK12::TextFromString(&out, &string);
		return out;
	}

	int ButtonInput(int index, int count)
	{
		if (index == 0)
			return ButtonInputs[0];

		if (index == count - 1)
			return ButtonInputs[MaxButtons - 1];

		return ButtonInputs[1];
	}

	void Open(MessageBoxRequest& req)
	{
		req.lpBox = new MK12::UIMessageBox;
		MK12::UIMessageBox* box = req.lpBox;

		MK12UE::FText body = ToGameText(req.body);
		req.lpPlayer = MenuPlayer();
		keptPresses = 0;
		MK12::MessageBoxConstruct(box, req.lpPlayer, &body, MESSAGE_BOX_STYLE);
		body.Release();
		box->bPausesGame = req.pausesGame;

		if (!req.title.IsEmpty() && MK12::MessageBoxSetTitle)
		{
			MK12UE::FText title = ToGameText(req.title);
			MK12::MessageBoxSetTitle(box, &title);
			title.Release();
		}

		int count = (int)req.buttons.size();

		for (int i = 0; i < count; i++)
		{
			MK12UE::FText label = ToGameText(req.buttons[i]);

			MK12::FMessageBoxDelegate onPick;

			if (MK12::MessageBoxCallback.IsReady())
				MK12::MessageBoxCallback.Fill(&onPick);

			int32_t idCount = (int32_t)wcslen(HookInfo.szButtonId) + 1;
			MK12UE::FString id = { (wchar_t*)HookInfo.szButtonId, idCount, idCount };
			MK12::MessageBoxAddButton(box, i, &label, ButtonInput(i, count), &onPick, &id);
			label.Release();
		}

		MK12::MessageBoxShow(box);

		if (SettingsMgr->ShouldLog(Log::Verbose))
			printf("GameMessageBox: Showing %ls\n", req.body.szValue.c_str());
	}

	void DeleteRequest(MessageBoxRequest* req)
	{
		if (req->lpBox)
		{
			MK12::MessageBoxDestruct(req->lpBox);
			delete req->lpBox;
		}

		delete req;
	}

	void Finish(MessageBoxRequest* req, int picked, std::vector<PendingCallback>& callbacks)
	{
		if (!req)
			return;

		bool isDone = Advance(*req, Phase::Done);
		if (isDone)
			InterlockedDecrement(&pendingCount);

		if (isDone && (req->onClose || req->onAnswer || req->onPick))
		{
			PendingCallback done = {};
			done.onClose = req->onClose;
			done.onAnswer = req->onAnswer;
			done.onPick = req->onPick;
			done.picked = picked;
			callbacks.push_back(done);
		}

		DeleteRequest(req);
	}

	bool Contains(const std::vector<Handle>& handles, Handle id)
	{
		for (size_t i = 0; i < handles.size(); i++)
		{
			if (handles[i] == id)
				return true;
		}

		return false;
	}

	void Tick()
	{
		if (!IsReady() || (!pendingCount && !closeAllRequested && !dismissRequested))
			return;

		bool isSafe = GameState::CanShowUI();

		std::vector<PendingCallback> callbacks;

		if (InterlockedExchange(&closeAllRequested, 0))
		{
			std::vector<MessageBoxRequest*> dropped;
			AcquireSRWLockExclusive(&QueueLock);
			dropped.swap(Queue);
			ReleaseSRWLockExclusive(&QueueLock);

			for (size_t i = 0; i < dropped.size(); i++)
				Finish(dropped[i], Closed, callbacks);

			if (current)
				MK12::MessageBoxClose(current->lpBox, false, false);

			Finish(current, Closed, callbacks);
			current = nullptr;
		}

		if (InterlockedExchange(&dismissRequested, 0))
		{
			std::vector<Handle> dismissed;
			std::vector<MessageBoxRequest*> dropped;

			AcquireSRWLockExclusive(&QueueLock);
			dismissed.swap(DismissRequests);

			for (size_t i = 0; i < Queue.size();)
			{
				if (Contains(dismissed, Queue[i]->id))
				{
					dropped.push_back(Queue[i]);
					Queue.erase(Queue.begin() + i);
				}
				else
					i++;
			}

			ReleaseSRWLockExclusive(&QueueLock);

			for (size_t i = 0; i < dropped.size(); i++)
				Finish(dropped[i], Closed, callbacks);

			if (current && Contains(dismissed, current->id))
			{
				MK12::MessageBoxClose(current->lpBox, false, false);
				Finish(current, Closed, callbacks);
				current = nullptr;
			}
		}

		if (current)
		{
			if (!isSafe)
			{
				MK12::MessageBoxClose(current->lpBox, false, false);
				Finish(current, Closed, callbacks);
				current = nullptr;
			}
			else if (current->lpBox->IsClosed())
			{
				int picked = current->lpBox->PickedIndex;
				if (picked < 0 || picked >= (int)current->buttons.size())
					picked = Closed;

				Finish(current, picked, callbacks);
				current = nullptr;
			}
		}

		if (!current && isSafe)
		{
			MessageBoxRequest* next = nullptr;
			AcquireSRWLockExclusive(&QueueLock);

			if (!Queue.empty())
			{
				next = Queue[0];
				Queue.erase(Queue.begin());
			}

			ReleaseSRWLockExclusive(&QueueLock);

			if (next && Advance(*next, Phase::Showing))
			{
				Open(*next);
				current = next;
			}
			else if (next)
				DeleteRequest(next);
		}

		isTakingInput = current && !current->buttons.empty();
		if (!isTakingInput)
			keptPresses = 0;

		for (size_t i = 0; i < callbacks.size(); i++)
		{
			PendingCallback& done = callbacks[i];
			if (done.onClose)
				done.onClose();
			else if (done.onAnswer)
				done.onAnswer(done.picked == 0);
			else if (done.onPick)
				done.onPick(done.picked);
		}
	}

	void MessageBoxTick(void*)
	{
		Tick();
	}

	void ToastTick(void*)
	{
		GameToast::Tick();
	}

	int MessageBoxInputUpdate(void* input, void*)
	{
		if (!IsTakingInput())
			return 0;

		OnInputUpdate((MK12::FPlayerInput*)input);
		return 1;
	}

	int MessageBoxInputPressed(void* player, int32_t input, void* id, uint32_t flags, void*)
	{
		if (!IsTakingInput())
			return SDK_PASS;

		if (!IsOwnButton((MK12UE::FString*)id))
			return 0;

		Input::GamePressed(player, input, (MK12UE::FString*)id, flags);
		return TakePress(input);
	}

	void AddInputHandlers()
	{
		Events::AddHandler(Events::Id::InputUpdate, (void*)MessageBoxInputUpdate, nullptr, Events::Priority::MessageBox);
		Events::AddHandler(Events::Id::InputPressed, (void*)MessageBoxInputPressed, nullptr, Events::Priority::MessageBox);
	}

	bool Hook()
	{
		printf("\n==GameMessageBoxHooks==\n");
		Events::AddHandler(Events::Id::FrameTick, (void*)MessageBoxTick, nullptr, Events::Priority::MessageBox);
		Events::AddHandler(Events::Id::FrameTick, (void*)ToastTick, nullptr, Events::Priority::Toast);
		uint64_t patAddr;

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pTextFromString, "TextFromString");
		if (patAddr)
			MK12::TextFromString = (MK12::TextFromStringType*)ProcessPatch::ResolveDestination(patAddr + 4);

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pMessageBoxSetTitle, "MessageBoxSetTitle");
		if (patAddr)
			MK12::MessageBoxSetTitle = (MK12::MessageBoxSetTitleType*)ProcessPatch::ResolveDestination(patAddr + 15);

		MK12::FindText = (MK12::FindTextType*)GamePatcher->ResolvePattern(PatternsMgr->pFindText, "FindText");
		MK12::MessageBoxConstruct = (MK12::MessageBoxConstructType*)GamePatcher->ResolvePattern(PatternsMgr->pMessageBoxConstruct, "MessageBoxConstruct");
		MK12::MessageBoxAddButton = (MK12::MessageBoxAddButtonType*)GamePatcher->ResolvePattern(PatternsMgr->pMessageBoxAddButton, "MessageBoxAddButton");
		MK12::MessageBoxShow = (MK12::MessageBoxShowType*)GamePatcher->ResolvePattern(PatternsMgr->pMessageBoxShow, "MessageBoxShow");
		MK12::MessageBoxClose = (MK12::MessageBoxCloseType*)GamePatcher->ResolvePattern(PatternsMgr->pMessageBoxClose, "MessageBoxClose");
		MK12::MessageBoxDestruct = (MK12::MessageBoxDestructType*)GamePatcher->ResolvePattern(PatternsMgr->pMessageBoxDestruct, "MessageBoxDestruct");

		if (!IsReady())
		{
			printfError("Game Message Box not working!");
			return false;
		}

		MK12::GetLocalPlayerInfo = (MK12::GetLocalPlayerInfoType*)GamePatcher->ResolvePattern(PatternsMgr->pLocalPlayerInfo, "LocalPlayerInfo");
		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pLocalPlayerPlayer, "LocalPlayerPlayer");
		if (patAddr)
			MK12::LocalPlayerInfoPlayerOffset = (uint32_t)ProcessPatch::GetMemberOffset(patAddr + 17); // mov rax, [rax+38h] // 0x38

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pMessageBoxCallback, "MessageBoxCallback");
		if (patAddr)
		{
			MK12::MessageBoxCallback.Function = (void*)ProcessPatch::ResolveDestination(patAddr, 3, 7, 4);
			MK12::MessageBoxCallback.VTable = (void*)ProcessPatch::ResolveDestination(patAddr + 11, 3, 7, 4);
			MK12::MessageBoxCallback.Invoker = (void*)ProcessPatch::ResolveDestination(patAddr + 22, 3, 7, 4);
		}

		if (!MK12::GetLocalPlayerInfo || !MK12::MessageBoxCallback.IsReady())
			printfWarning("Game Message Box: Keyboard, controller and sounds may not work on its buttons");

		AddInputHandlers();

		Input::Hook();

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pToastDriverCall, "ToastDriverCall");
		if (patAddr)
			MK12::ToastDriver = (MK12::ToastDriverType*)ProcessPatch::ResolveDestination(patAddr);

		MK12::ToastEnqueue = (MK12::ToastEnqueueType*)GamePatcher->ResolvePattern(PatternsMgr->pToastEnqueue, "ToastEnqueue");
		MK12::Realloc = (MK12::ReallocType*)GamePatcher->ResolvePattern(PatternsMgr->pRealloc, "Realloc");

		if (!GameToast::IsReady())
			printfWarning("Game Toast not found, notifications won't show");

		if (!MK12::MessageBoxSetTitle)
			printfWarning("Game Message Box titles not found, popups show without them");

		printfSuccess("Game Message Box On");
		return true;
	}
}
