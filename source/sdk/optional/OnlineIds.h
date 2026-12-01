#pragma once

namespace OnlineIds {
	void Store(const wchar_t* text);

	// Game thread
	void Read();
	void Tick();
	bool GaveUp();

	void SetSubsystemGetter(void* getter);
	bool IsReady();

	void SetOnlineCheck(void* localProfiles, void* profileOnline);
	bool HasOnlineCheck();
	void* LocalProfile();
	void SetAuthReaders(void* tokenGetter, void* registryGetter, void* playerLookup);

	bool IsOnline();
}
