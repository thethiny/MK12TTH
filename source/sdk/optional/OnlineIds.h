#pragma once
#include "sdk/game/mkutils.h"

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
	bool Hook();
}

namespace HookMetadata {
	struct UserKeysStruct {
		PyString szPlatform = "";
		PyString szPlatformTicket = "";
		PyString szAccessToken = "";
	};

	struct ProfileInfo {
		wchar_t* Platform = nullptr;
		wchar_t* PlatformId = nullptr;
		wchar_t* SaveKey = nullptr;
		wchar_t* HydraId = nullptr;
		wchar_t* WBId = nullptr;
	};

	extern UserKeysStruct		sUserKeys;
	extern ProfileInfo			UserProfileInfo;
}
