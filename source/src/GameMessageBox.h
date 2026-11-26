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
	typedef void (AnswerCallback)(bool bYes);
	typedef void (PickCallback)(int Picked);

	struct Text {
		std::wstring Value;
		std::wstring Namespace;

		Text() {}
		Text(const wchar_t* Plain)
			: Value(Plain ? Plain : L"") {}
		Text(const std::wstring& Plain)
			: Value(Plain) {}

		static Text Plain(const std::string& Utf8);
		static Text Key(const wchar_t* Namespace, const wchar_t* Key);
		bool IsEmpty() const { return Value.empty(); }
	};

	namespace Labels {
		Text OK();
		Text Yes();
		Text No();
		Text Cancel();
		Text Confirm();
		Text Back();
	}

	Handle Confirm(const Text& Body, CloseCallback* OnClose = nullptr, const Text& Title = Text(), bool bPausesGame = false);
	Handle Ask(const Text& Body, AnswerCallback* OnAnswer, const Text& Title = Text(),
		const Text& Yes = Labels::Yes(), const Text& No = Labels::No(), bool bPausesGame = false);
	Handle Choose(const Text& Body, const std::vector<Text>& Buttons, PickCallback* OnPick, const Text& Title = Text(), bool bPausesGame = false);
	Handle Notice(const Text& Body, const Text& Title = Text(), bool bPausesGame = false);
	void Dismiss(Handle Box);

	bool IsReady();
	MK12::FText ToGameText(const Text& text);
	size_t Pending();
	bool IsTakingInput();
	bool IsOwnButton(const MK12::FString* Id);
	void OnInputUpdate(MK12::FPlayerInput* Input);
	bool TakePress(int32_t Input);
	void CloseAll();

	void Tick();
}
