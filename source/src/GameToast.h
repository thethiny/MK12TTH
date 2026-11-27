#pragma once
#include "GameMessageBox.h"

namespace GameToast {
	constexpr int32_t DefaultDuration = -1; // don't use 0, it conflicts with other states
	constexpr int32_t ActionDuration = 600; // free to change

	typedef void (AcceptCallback)();

	bool IsReady();
	bool IsUp();
	void Show(const GameMessageBox::MessageText& title, const GameMessageBox::MessageText& subtitle = GameMessageBox::MessageText(), AcceptCallback* onAccept = nullptr);

	void Tick();
}
