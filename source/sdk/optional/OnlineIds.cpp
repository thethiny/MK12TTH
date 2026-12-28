#include "sdk/game/mkutils.h"
#include "OnlineIds.h"

#include "sdk/core/Events.h"
#include "sdk/core/LogFile.h"
#include "sdk/core/Features.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"
#include "sdk/services/GameBuild.h"
#include "sdk/services/GameState.h"
#include "sdk/settings/eSettingsManager.h"
#include <Windows.h>
#include <string>
#include <vector>
#include <cstring>

HookMetadata::UserKeysStruct		HookMetadata::sUserKeys;
HookMetadata::ProfileInfo			HookMetadata::UserProfileInfo;

namespace OnlineIds {
	constexpr ULONGLONG	RETRY_DELAY			= 3000;
	constexpr ULONGLONG	READ_WINDOW			= 60000; // Default game timeouts
	constexpr int32_t	LOCAL_PLAYER		= 0;
	constexpr ULONGLONG	AUTH_RETRY			= 3000;
	constexpr ULONGLONG	AUTH_REFRESH		= 30000;
	constexpr size_t	AUTH_TEXT			= 4096;
	constexpr size_t	PLAYER_TICKET		= 0x138;
	constexpr size_t	PLAYER_CREDENTIAL	= 0x378;
	constexpr size_t	CREDENTIAL_TICKET	= 0x18;

	struct SharedRef {
		void* Object	= nullptr;
		void* Counter	= nullptr;
	};

	typedef void*					(__fastcall SubsystemGetterType)();
	typedef void					(__fastcall GetIdentityType)(void* subsystem, SharedRef* out);
	typedef void					(__fastcall GetPlayerIdType)(void* identity, SharedRef* out, int32_t localPlayer);
	typedef MK12UE::FString*		(__fastcall ToStringType)(void* id, MK12UE::FString* out);
	typedef MK12UE::TArray<void*>* 	(__fastcall GetLocalProfilesType)();
	typedef bool					(__fastcall IsProfileOnlineType)(void* profile);
	typedef MK12UE::FString*		(__fastcall AuthTokenType)(void* unused, MK12UE::FString* out, int32_t localPlayer);
	typedef void*					(__fastcall AuthRegistryType)();
	typedef SharedRef*				(__fastcall AuthPlayerType)(void* registry, SharedRef* out, int32_t localPlayer);

	typedef void					(__fastcall DestroyType)(void* counter);
	typedef void					(__fastcall DeleteType)(void* counter, int flags);

	static SubsystemGetterType*		GetSubsystem		= nullptr;
	static GetLocalProfilesType*	GetLocalProfiles	= nullptr;
	static IsProfileOnlineType*		IsProfileOnline		= nullptr;
	static AuthTokenType*			GetAuthToken		= nullptr;
	static AuthRegistryType*		GetAuthRegistry		= nullptr;
	static AuthPlayerType*			GetAuthPlayer		= nullptr;
	static int32_t					identitySlot		= 0; // 0x80 / 8
	static int32_t					playerIdSlot		= 0; // 0xF0 / 8
	static int32_t					toStringSlot		= 0; // 0x30 / 8
	static uint32_t					playerClient		= 0; // 0x2B0
	static ULONGLONG				lastTry				= 0;
	static ULONGLONG				lastAuthTry			= 0;
	static ULONGLONG				windowStart			= 0;
	static uint32_t					seenMainMenus		= 0;
	static bool						gameOnline			= false;
	static bool						gaveUp				= false;

	void* Virtual(void* object, size_t slot)
	{
		return (*(void***)object)[slot];
	}

	void Release(SharedRef& ref)
	{
		if (!ref.Counter)
			return;

		volatile LONG* counts = (volatile LONG*)((char*)ref.Counter + 8);
		if (InterlockedDecrement(&counts[0]) == 0)
		{
			((DestroyType*)Virtual(ref.Counter, 0))(ref.Counter);

			if (InterlockedDecrement(&counts[1]) == 0)
				((DeleteType*)Virtual(ref.Counter, 1))(ref.Counter, 1);
		}

		ref.Object = nullptr;
		ref.Counter = nullptr;
	}

	std::vector<std::wstring> Split(const std::wstring& text, wchar_t separator)
	{
		std::vector<std::wstring> parts;
		size_t start = 0;

		while (true)
		{
			size_t end = text.find(separator, start);
			if (end == std::wstring::npos)
			{
				parts.push_back(text.substr(start));
				return parts;
			}

			parts.push_back(text.substr(start, end - start));
			start = end + 1;
		}
	}

	void Keep(wchar_t** field, const std::wstring& value, const char* name, bool isSecret)
	{
		if (*field || value.empty())
			return;

		*field = new wchar_t[value.size() + 1];
		wcscpy_s(*field, value.size() + 1, value.c_str());

		if (!SettingsMgr->ShouldLogProfile())
			return;

		if (isSecret)
			printfSecret((std::string(name) + " extracted: ").c_str(), *field);
		else
			printf("%s extracted: %ls\n", name, *field);
	}

	void Store(const wchar_t* text)
	{
		if (!text || !*text)
			return;

		HookMetadata::ProfileInfo& info = HookMetadata::UserProfileInfo;

		std::vector<std::wstring> parts = Split(text, L'/');
		std::vector<std::wstring> platform = Split(parts[0], L'|');
		size_t colon = platform[0].find(L':');
		if (colon != std::wstring::npos)
		{
			Keep(&info.Platform, platform[0].substr(0, colon), "Platform", false);
			Keep(&info.PlatformId, platform[0].substr(colon + 1), "PlatformId", true);
		}

		if (platform.size() >= 2)
			Keep(&info.PlatformId, platform[1], "PlatformId", true);

		if (parts.size() >= 2)
			Keep(&info.HydraId, parts[1], "HydraId", true);

		if (parts.size() >= 3)
			Keep(&info.WBId, parts[2], "WBId", true);
	}

	void SetSubsystemGetter(void* getter)
	{
		GetSubsystem = (SubsystemGetterType*)getter;
	}

	bool IsReady()
	{
		return GetSubsystem != nullptr;
	}

	void Read()
	{
		if (!GetSubsystem)
			return;

		void* subsystem = GetSubsystem();
		if (!subsystem)
			return;

		SharedRef identity, playerId;
		((GetIdentityType*)Virtual(subsystem, identitySlot))(subsystem, &identity);

		if (identity.Object)
			((GetPlayerIdType*)Virtual(identity.Object, playerIdSlot))(identity.Object, &playerId, LOCAL_PLAYER);

		if (playerId.Object)
		{
			MK12UE::FString out = { nullptr, 0, 0 };
			MK12UE::FString* result = ((ToStringType*)Virtual(playerId.Object, toStringSlot))(playerId.Object, &out);
			std::wstring text;
			if (result && result->Data)
				text = result->Data;

			if (result && result != &out && result->Data && MK12::MemoryFree)
			{
				MK12::MemoryFree(result->Data);
				MK12UE::FString empty = { nullptr, 0, 0 };
				*result = empty;
			}

			if (out.Data && MK12::MemoryFree)
				MK12::MemoryFree(out.Data);

			if (SettingsMgr->ShouldLogProfile() && !text.empty())
				printfSecret("Online Id: ", text.c_str());

			Store(text.c_str());
		}

		Release(playerId);
		Release(identity);
	}

	void SetAuthReaders(void* tokenGetter, void* registryGetter, void* playerLookup)
	{
		GetAuthToken = (AuthTokenType*)tokenGetter;
		GetAuthRegistry = (AuthRegistryType*)registryGetter;
		GetAuthPlayer = (AuthPlayerType*)playerLookup;
	}

	bool Narrow(const wchar_t* text, char* out, size_t outSize)
	{
		if (!text || !*text)
			return false;

		return WideCharToMultiByte(CP_UTF8, 0, text, -1, out, (int)outSize, nullptr, nullptr) > 1;
	}

	unsigned ReadAuthRaw(char* token, size_t tokenSize, char* ticket, size_t ticketSize)
	{
		unsigned got = 0;
		__try
		{
			if (GetAuthToken)
			{
				MK12UE::FString out = { nullptr, 0, 0 };
				GetAuthToken(nullptr, &out, LOCAL_PLAYER);
				if (Narrow(out.Data, token, tokenSize))
					got |= 1;

				if (out.Data && MK12::MemoryFree)
					MK12::MemoryFree(out.Data);
			}

			if (GetAuthRegistry && GetAuthPlayer)
			{
				SharedRef ref;
				GetAuthPlayer(GetAuthRegistry(), &ref, LOCAL_PLAYER);
				char* player = (char*)ref.Object;
				if (player && playerClient && *(void**)(player + playerClient))
				{
					if (Narrow(((MK12UE::FString*)(player + PLAYER_TICKET))->Data, ticket, ticketSize))
						got |= 2;
					else if (char* credential = *(char**)(player + PLAYER_CREDENTIAL))
					{
						char* string = credential + CREDENTIAL_TICKET;
						size_t size = *(size_t*)(string + 0x10);
						size_t capacity = *(size_t*)(string + 0x18);
						const char* text = string;
						if (capacity >= 16)
							text = *(char**)string;

						if (text && size > 0 && size < ticketSize)
						{
							memcpy(ticket, text, size);
							ticket[size] = 0;
							got |= 2;
						}
					}
				}

				Release(ref);
			}
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			got = 0;
		}
		return got;
	}

	const char* PlatformName()
	{
		switch (GameBuild::Platform())
		{
		case GameBuild::PlatformKind::Steam:
			return "steam";
		case GameBuild::PlatformKind::Epic:
			return "epic";
		case GameBuild::PlatformKind::Xbox:
			return "xbox";
		default:
			// Unknown build, guess from the loaded dll
			if (GetModuleHandleW(L"EOSSDK-Win64-Shipping.dll"))
				return "epic";

			return "steam";
		}
	}

	void ReadAuth()
	{
		if (!GetAuthToken && !(GetAuthRegistry && GetAuthPlayer))
			return;

		static char token[AUTH_TEXT];
		static char ticket[AUTH_TEXT];

		token[0] = ticket[0] = 0;
		unsigned got = ReadAuthRaw(token, sizeof(token), ticket, sizeof(ticket));

		HookMetadata::UserKeysStruct& keys = HookMetadata::sUserKeys;
		if ((got & 1) && strcmp(keys.szAccessToken.c_str(), token) != 0)
		{
			keys.szAccessToken = token;

			if (SettingsMgr->ShouldLogProfile())
				printf("Access token read (%zu chars)\n", strlen(token));

			if (SettingsMgr->ShouldLog(Log::Verbose))
				printfSecret("Access Token: ", token);
		}

		if ((got & 2) && strcmp(keys.szPlatformTicket.c_str(), ticket) != 0)
		{
			keys.szPlatformTicket = ticket;

			if (SettingsMgr->ShouldLogProfile())
				printf("Platform ticket read (%zu chars)\n", strlen(ticket));

			if (SettingsMgr->ShouldLog(Log::Verbose))
				printfSecret("Platform Ticket: ", ticket);
		}

		if (got && keys.szPlatform.empty())
		{
			keys.szPlatform = PlatformName();

			if (SettingsMgr->ShouldLogProfile())
				printf("Platform: %s\n", keys.szPlatform.c_str());
		}
	}

	bool AskOnline();

	void TickAuth(ULONGLONG now)
	{
		ULONGLONG wait = AUTH_REFRESH;
		if (HookMetadata::sUserKeys.szAccessToken.empty())
			wait = AUTH_RETRY;

		if (now - lastAuthTry < wait)
			return;

		if (HasOnlineCheck() && !AskOnline())
			return;

		lastAuthTry = now;
		ReadAuth();
	}

	bool GaveUp()
	{
		return gaveUp;
	}

	void SetOnlineCheck(void* localProfiles, void* profileOnline)
	{
		GetLocalProfiles = (GetLocalProfilesType*)localProfiles;
		IsProfileOnline = (IsProfileOnlineType*)profileOnline;
	}

	bool AskOnline()
	{
		if (!GetLocalProfiles || !IsProfileOnline)
			return false;

		MK12UE::TArray<void*>* profiles = GetLocalProfiles();

		for (int32_t i = 0; profiles && i < profiles->ElementsCount; i++)
		{
			if (profiles->Data[i] && IsProfileOnline(profiles->Data[i]))
				return true;
		}

		return false;
	}

	void* LocalProfile()
	{
		if (!GetLocalProfiles)
			return nullptr;

		MK12UE::TArray<void*>* profiles = GetLocalProfiles();
		if (!profiles || profiles->ElementsCount <= 0)
			return nullptr;

		return profiles->Data[0];
	}

	bool IsOnline()
	{
		return gameOnline;
	}

	bool HasOnlineCheck()
	{
		return GetLocalProfiles && IsProfileOnline;
	}

	void Tick()
	{
		if (!Features::IsActive(Features::Id::ProfileGetter) || !GameState::CanShowUI())
			return;

		ULONGLONG now = GetTickCount64();
		TickAuth(now);

		if (!GetSubsystem)
			return;

		bool haveIds = HookMetadata::UserProfileInfo.HydraId != nullptr;

		uint32_t mainMenus = GameState::MainMenuEntries();
		if (mainMenus != seenMainMenus)
		{
			seenMainMenus = mainMenus;

			if (!haveIds)
			{
				Read();

				if (!HasOnlineCheck())
					windowStart = now;
			}
		}

		bool isOnline = AskOnline();
		if (isOnline && !gameOnline && !haveIds)
		{
			windowStart = now;
			lastTry = 0;
			gaveUp = false;
		}

		gameOnline = isOnline;

		if (!windowStart || haveIds)
		{
			windowStart = 0;
			return;
		}

		if (now - windowStart > READ_WINDOW)
		{
			windowStart = 0;
			gaveUp = true;

			if (SettingsMgr->ShouldLogProfile())
				printf("Online Id: not signed in online, keeping what the platform gave\n");

			return;
		}

		if (now - lastTry < RETRY_DELAY)
			return;

		lastTry = now;
		Read();
	}

	bool SafeWcsCmp(const wchar_t* a, const wchar_t* b)
	{
		if (!a && !b)
			return true;

		if (!a || !b)
			return false;

		return wcscmp(a, b) == 0;
	}

	wchar_t* MKWScanfProxyForCrypto(wchar_t* ResultString, const wchar_t* Format, ...)
	{
		va_list args;
		va_start(args, Format);
		wchar_t* arg0 = va_arg(args, wchar_t*);
		wchar_t* arg1 = va_arg(args, wchar_t*);
		wchar_t* arg2 = va_arg(args, wchar_t*);
		va_end(args);

		if (!Features::IsActive(Features::Id::ProfileGetter))
			return MK12::MKWScanf(ResultString, Format, arg0, arg1, arg2);

		auto SafeStringCopy = [](const wchar_t* src) -> wchar_t* {
			if (!src)
				return nullptr;

			size_t len = wcslen(src) + 1;
			wchar_t* copy = new wchar_t[len];
			wcscpy(copy, src);
			return copy;
		};

		if (!SafeWcsCmp(HookMetadata::UserProfileInfo.Platform, arg0) || !SafeWcsCmp(HookMetadata::UserProfileInfo.PlatformId, arg1) || !SafeWcsCmp(HookMetadata::UserProfileInfo.SaveKey, arg2))
		{
			delete[] HookMetadata::UserProfileInfo.Platform;
			delete[] HookMetadata::UserProfileInfo.PlatformId;
			delete[] HookMetadata::UserProfileInfo.SaveKey;

			HookMetadata::UserProfileInfo.Platform = SafeStringCopy(arg0);
			HookMetadata::UserProfileInfo.PlatformId = SafeStringCopy(arg1);
			HookMetadata::UserProfileInfo.SaveKey = SafeStringCopy(arg2);

			if (SettingsMgr->ShouldLogProfile())
			{
				printf("Stored Profile Info:\n\tPlatform: %ws\n", arg0);
				printfSecret("\tPlatformId: ", arg1);
				printfSecret("\tSaveKey: ", arg2);
			}
		}

		// Now call real function with full argsCopy
		return MK12::MKWScanf(ResultString, Format, arg0, arg1, arg2);
	}

	void ProfileTick(void*)
	{
		Tick();
	}

	bool Hook()
	{
		printf("\n==ProfileGetterHooks==\n");
		Events::AddHandler(Events::Id::FrameTick, (void*)ProfileTick, nullptr, Events::Priority::Profile);
		uint64_t patAddr = GamePatcher->ResolvePattern(PatternsMgr->pOnlineSubsystem, "OnlineSubsystem");
		if (patAddr)
		{
			identitySlot = ProcessPatch::GetVTableIndex(patAddr + 15); // call [r8+80h] // 0x80
			playerIdSlot = ProcessPatch::GetVTableIndex(patAddr + 49); // call [r9+0F0h] // 0xF0
			toStringSlot = ProcessPatch::GetVTableIndex(patAddr + 72); // call [rax+30h] // 0x30
		}

		if (patAddr && identitySlot && playerIdSlot && toStringSlot)
			SetSubsystemGetter((void*)ProcessPatch::ResolveDestination(patAddr));
		else
			printfWarning("[Profile Getter]::online ids only show once Floyd's challenges are read");

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pOnlineCheck, "OnlineCheck");
		if (patAddr)
			SetOnlineCheck((void*)ProcessPatch::ResolveDestination(patAddr + 3), (void*)ProcessPatch::ResolveDestination(patAddr + 27));
		else
			printfWarning("[Profile Getter]::can't tell offline from online, online ids are read for a minute from the main menu");

		patAddr = GamePatcher->ResolvePattern(PatternsMgr->pAuthToken, "AuthToken");
		if (patAddr)
		{
			SetAuthReaders((void*)patAddr, (void*)ProcessPatch::ResolveDestination(patAddr + 21), (void*)ProcessPatch::ResolveDestination(patAddr + 37));
			playerClient = (uint32_t)ProcessPatch::GetMemberOffset(ProcessPatch::ResolveDestination(patAddr + 55) + 30); // mov rcx, [rcx+2B0h] // 0x2B0
		}
		else
			printfWarning("[Profile Getter]::the access token and the platform ticket can't be read in this version of the game");

		//return GamePatcher->ProxyByPattern(PatternsMgr->pProfileGetter, "ProfileGetter", 30,
		//	MKWScanfProxyForCrypto, &MK12::MKWScanf, PATCH_CALL);
		// No save key setting on Xbox, the function isn't there
		if (GameBuild::Platform() == GameBuild::PlatformKind::Xbox)
		{
			printfInfo(Show::Always, "[Profile Getter]::Xbox has no save key to read");
			return true;
		}

		return GamePatcher->ProxyByPattern(PatternsMgr->pProfileGetter, "ProfileGetter", 30,
			MKWScanfProxyForCrypto, &MK12::MKWScanf, PATCH_CALL);
	}
}
