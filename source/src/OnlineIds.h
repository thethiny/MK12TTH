#pragma once

namespace OnlineIds {
	void Store(const wchar_t* Text);

	// Game thread
	void Read();
	void Tick();
	bool GaveUp();

	void SetSubsystemGetter(void* Getter);
	bool IsReady();

	void SetOnlineCheck(void* LocalProfiles, void* ProfileOnline);
	bool HasOnlineCheck();
	void* LocalProfile();
	void SetAuthReaders(void* TokenGetter, void* RegistryGetter, void* PlayerLookup);

	bool IsOnline();
}
