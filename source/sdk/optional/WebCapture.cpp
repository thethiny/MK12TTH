#include "sdk/game/mkutils.h"
#include "WebCapture.h"

#include "sdk/core/LogFile.h"
#include "sdk/core/Features.h"
#include "sdk/game/mk12.h"
#include "sdk/game/AGBinary.h"
#include "sdk/patch/GamePatchManager.h"
#include "sdk/services/GameBuild.h"
#include "OnlineIds.h"
#include <string>
#include <unordered_map>

HookMetadata::ActiveMods			HookMetadata::ActiveModsMap;

bool HookMetadata::HasResponseCapture()
{
	if (!ActiveModsMap.count("bCurlResponseCapture"))
		return false;

	return ActiveModsMap["bCurlResponseCapture"];
}

namespace CurlOpt {
	constexpr __int64 URL = 10002;
	constexpr __int64 HEADERDATA = 10029;
	constexpr __int64 PRIVATE = 10103;
}

namespace WebCapture {
	static std::unordered_map<__int64, std::string> CurlHandleUrls;
	static std::unordered_map<__int64, MK12::CURL::HTTPRequestWrapper*> CurlHandleStructs;

	static bool curlSawRequest = false;
	static bool curlSawResponse = false;

	static MK12::CurlSetOptType*			originalSetOpt			= nullptr;
	static MK12::CurlMultiAddHandleType*	originalMultiAddHandle	= nullptr;
	static MK12::CurlMultiInfoReadType*		originalMultiInfoRead	= nullptr;

	void CurlCleanupIfDone()
	{
		if (curlSawRequest && (!HookMetadata::HasResponseCapture() || curlSawResponse))
		{
			CurlHandleUrls.clear();
			CurlHandleStructs.clear();
		}
	}

	__int64 __fastcall CurlSetOptProxy(__int64 handle, __int64 option, __int64 value)
	{
		if (!Features::IsActive(Features::Id::Curl))
			return originalSetOpt(handle, option, value);

		if (option == CurlOpt::URL && value)
		{
			CurlHandleUrls[handle] = (const char*)value;

			if (SettingsMgr->ShouldFlood(SettingsMgr->Floods.bCurl))
				printf("[CURL]::URL %s\n", (const char*)value);
		}
		else
		{
			if ((option == CurlOpt::HEADERDATA || option == CurlOpt::PRIVATE) && value)
				CurlHandleStructs[handle] = (MK12::CURL::HTTPRequestWrapper*)value;

			if (SettingsMgr->ShouldFlood(SettingsMgr->Floods.bCurl))
				printf("[CURL]::setopt handle=%p option=%lld value=%p\n", (void*)handle, option, (void*)value);
		}

		return originalSetOpt(handle, option, value);
	}

	void ParseAccessRequest(MK12::CURL::HTTPRequestWrapper* wrapper)
	{
		char* data = nullptr;
		int32_t size = 0;

		if (!wrapper->GetRequestBody(&data, &size))
			return;

		int32_t cursor = 0;
		if (!AGBinary::FindKey(data, size, cursor, "auth"))
			return;

		int32_t count = AGBinary::EnterMap(data, size, cursor);
		if (count < 0)
			return;

		for (int32_t i = 0; i < count; i++)
		{
			std::string key = AGBinary::ReadString(data, size, cursor);
			if (key == "fail_on_missing")
			{
				AGBinary::Skip(data, size, cursor);
				continue;
			}

			if (!key.empty())
			{
				std::string ticket = AGBinary::ReadString(data, size, cursor);
				if (!ticket.empty())
				{
					HookMetadata::sUserKeys.szPlatform = key;
					HookMetadata::sUserKeys.szPlatformTicket = ticket;
					printfSuccess("Ticket captured for %s (%zu chars)", key.c_str(), ticket.size());

					if (SettingsMgr->ShouldLog(Log::Verbose))
					{
						printf("Stored Auth Info:\n\tPlatform: %s\n", key.c_str());
						printfSecret("\tTicket: ", ticket.c_str());
					}

					CurlCleanupIfDone();
					return;
				}
			}

			AGBinary::Skip(data, size, cursor);
		}

		printfWarning("[ParseAccessRequest]::failed to extract platform ticket from %d bytes", size);
	}

	void ParseAccessResponse(MK12::CURL::HTTPRequestWrapper* wrapper)
	{
		char* data = nullptr;
		int32_t size = 0;

		if (!wrapper->GetResponseBody(&data, &size))
			return;

		std::string token = AGBinary::GetString(data, size, "token");
		if (token.empty())
			return;

		HookMetadata::sUserKeys.szAccessToken = token;
		printfSuccess("Access token captured (%zu chars)", token.size());

		if (SettingsMgr->ShouldLog(Log::Verbose))
		{
			printf("Stored Access Token:\n");
			printfSecret("\t", token.c_str());
		}

		CurlCleanupIfDone();
	}

	__int64 __fastcall CurlMultiAddHandleProxy(__int64 multiHandle, __int64 easyHandle)
	{
		if (!Features::IsActive(Features::Id::Curl))
			return originalMultiAddHandle(multiHandle, easyHandle);

		if (SettingsMgr->ShouldFlood(SettingsMgr->Floods.bCurl))
			printf("[CURL]::multi_add_handle multi=%p easy=%p\n", (void*)multiHandle, (void*)easyHandle);

		if (!curlSawRequest)
		{
			if (CurlHandleStructs.count(easyHandle))
				ParseAccessRequest(CurlHandleStructs[easyHandle]);
		}

		return originalMultiAddHandle(multiHandle, easyHandle);
	}

	__int64 __fastcall CurlMultiInfoReadProxy(__int64 multiHandle, __int64* msgsInQueue)
	{
		__int64 result = originalMultiInfoRead(multiHandle, msgsInQueue);

		if (result && Features::IsActive(Features::Id::Curl))
		{
			if (SettingsMgr->ShouldFlood(SettingsMgr->Floods.bCurl))
				printf("[CURL]::multi_info_read result=%p msgs_in_queue=%lld\n", (void*)result, msgsInQueue ? *msgsInQueue : -1);

			if (*(uint32_t*)result == 1)
			{
				__int64 easyHandle = *(__int64*)(result + 8);

				if (!curlSawResponse)
				{
					if (CurlHandleUrls.count(easyHandle) && CurlHandleUrls[easyHandle].find("/access") != std::string::npos && CurlHandleStructs.count(easyHandle))
						ParseAccessResponse(CurlHandleStructs[easyHandle]);
				}

				CurlHandleUrls.erase(easyHandle);
			}
		}

		return result;
	}

	// Xbox uses dll, Steam/Epic inline
	uint64_t FindCurlFunction(const std::string& pattern, const char* patternName, uint64_t patternOffset, const char* exportName)
	{
		if (GameBuild::Platform() == GameBuild::PlatformKind::Xbox)
		{
			HMODULE xcurl = GetModuleHandleW(L"XCurl.dll");
			if (!xcurl)
				xcurl = LoadLibraryW(L"XCurl.dll"); // WinApi call

			uint64_t address = xcurl ? (uint64_t)GetProcAddress(xcurl, exportName) : 0;
			if (!address)
				printfError("[Curl]::%s not found in XCurl.dll", exportName);

			return address;
		}

		if (pattern.empty())
			return 0;

		uint64_t patAddr = GamePatcher->ResolvePattern(pattern, patternName);
		return patAddr ? patAddr - patternOffset : 0;
	}

	bool Hook()
	{
		printf("\n==PatchCurl==\n");
		int capabilities = 0;

		// URL Redirect capability
		//if (!PatternsMgr->pCurlSetOpt.empty())
		//{
		//	uint64_t patAddr = GamePatcher->ResolvePattern(PatternsMgr->pCurlSetOpt, "CurlSetOpt");
		//	if (patAddr)
		//		MK12::CurlSetOpt = (MK12::CurlSetOptType*)(patAddr - 0x12);
		//
		//	if (patAddr && GamePatcher->ProxyFunctionAt(patAddr - 0x12, CurlSetOptProxy, &originalSetOpt, "curl_easy_setopt"))
		uint64_t setOpt = FindCurlFunction(PatternsMgr->pCurlSetOpt, "CurlSetOpt", 0x12, "curl_easy_setopt");
		if (setOpt)
		{
			MK12::CurlSetOpt = (MK12::CurlSetOptType*)setOpt;

			if (GamePatcher->ProxyFunctionAt(setOpt, CurlSetOptProxy, &originalSetOpt, "curl_easy_setopt"))
			{
				HookMetadata::ActiveModsMap["bCurlRedirect"] = true;
				printfSuccess("[Curl]::URL Redirect Enabled");
				capabilities++;
			}
		}

		// Request Capture capability
		//if (!PatternsMgr->pCurlMultiAddHandle.empty())
		//{
		//	uint64_t patAddr = GamePatcher->ResolvePattern(PatternsMgr->pCurlMultiAddHandle, "CurlMultiAddHandle");
		//	if (patAddr)
		//		MK12::CurlMultiAddHandle = (MK12::CurlMultiAddHandleType*)(patAddr - 0xD);
		//
		//	if (patAddr && GamePatcher->ProxyFunctionAt(patAddr - 0xD, CurlMultiAddHandleProxy, &originalMultiAddHandle, "curl_multi_add_handle"))
		uint64_t multiAddHandle = FindCurlFunction(PatternsMgr->pCurlMultiAddHandle, "CurlMultiAddHandle", 0xD, "curl_multi_add_handle");
		if (multiAddHandle)
		{
			MK12::CurlMultiAddHandle = (MK12::CurlMultiAddHandleType*)multiAddHandle;

			if (GamePatcher->ProxyFunctionAt(multiAddHandle, CurlMultiAddHandleProxy, &originalMultiAddHandle, "curl_multi_add_handle"))
			{
				HookMetadata::ActiveModsMap["bCurlRequestCapture"] = true;
				printfSuccess("[Curl]::Request Capture Enabled");
				capabilities++;
			}
		}

		// Response Capture capability
		//if (!PatternsMgr->pCurlMultiInfoRead.empty())
		//{
		//	uint64_t patAddr = GamePatcher->ResolvePattern(PatternsMgr->pCurlMultiInfoRead, "CurlMultiInfoRead");
		//	if (patAddr)
		//		MK12::CurlMultiInfoRead = (MK12::CurlMultiInfoReadType*)(patAddr - 0x13);
		//
		//	if (patAddr && GamePatcher->ProxyFunctionAt(patAddr - 0x13, CurlMultiInfoReadProxy, &originalMultiInfoRead, "curl_multi_info_read"))
		uint64_t multiInfoRead = FindCurlFunction(PatternsMgr->pCurlMultiInfoRead, "CurlMultiInfoRead", 0x13, "curl_multi_info_read");
		if (multiInfoRead)
		{
			MK12::CurlMultiInfoRead = (MK12::CurlMultiInfoReadType*)multiInfoRead;

			if (GamePatcher->ProxyFunctionAt(multiInfoRead, CurlMultiInfoReadProxy, &originalMultiInfoRead, "curl_multi_info_read"))
			{
				HookMetadata::ActiveModsMap["bCurlResponseCapture"] = true;
				printfSuccess("[Curl]::Response Capture Enabled");
				capabilities++;
			}
		}

		if (capabilities > 0)
			printfSuccess("Curl Interception Active (%d/3)", capabilities);
		else
			printfError("[Curl Interception]::No capabilities enabled");

		return capabilities > 0;
	}
}
