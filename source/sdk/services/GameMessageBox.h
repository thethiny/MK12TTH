#pragma once
#include <string>
#include <vector>
#include <cstdint>

namespace MK12 {
	class FString;
	class FText;
	struct FPlayerInput;
}

// Reference implementation by MVSI. The entire project was kicked off by that finding.
namespace GameMessageBox {
	constexpr int MaxButtons = 3;
	constexpr int Closed = -1;

	typedef uint64_t Handle;
	constexpr Handle NoHandle = 0;

	typedef void (CloseCallback)();
	typedef void (AnswerCallback)(bool answeredYes);
	typedef void (PickCallback)(int picked);

	struct MessageText {
		std::wstring szValue;
		std::wstring szNamespace;

		MessageText() {}
		MessageText(const wchar_t* plain)
		{
			if (plain)
				szValue = plain;
		}
		MessageText(const std::wstring& plain) : szValue(plain) {}

		static MessageText Plain(const std::string& utf8);
		static MessageText Key(const wchar_t* szNamespace, const wchar_t* key);
		bool IsEmpty() const { return szValue.empty(); }
	};

	namespace Labels {
		MessageText OK();
		MessageText Yes();
		MessageText No();
		MessageText Cancel();
		MessageText Confirm();
		MessageText Back();
	}

	Handle Confirm(const MessageText& body, CloseCallback* onClose = nullptr, const MessageText& title = MessageText(), bool pausesGame = false);
	Handle Ask(const MessageText& Body, AnswerCallback* OnAnswer, const MessageText& Title = MessageText(),
		const MessageText& Yes = Labels::Yes(), const MessageText& No = Labels::No(), bool bPausesGame = false);
	Handle Choose(const MessageText& body, const std::vector<MessageText>& buttons, PickCallback* onPick, const MessageText& title = MessageText(), bool pausesGame = false);
	Handle Notice(const MessageText& body, const MessageText& title = MessageText(), bool pausesGame = false);
	void Dismiss(Handle box);

	bool IsReady();
	MK12::FText ToGameText(const MessageText& messageText);
	size_t Pending();
	bool IsTakingInput();
	bool IsOwnButton(const MK12::FString* id);
	void OnInputUpdate(MK12::FPlayerInput* input);
	bool TakePress(int32_t input);
	void CloseAll();

	void Tick();
	bool Hook();
}
