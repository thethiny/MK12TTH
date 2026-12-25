#include "sdk/game/mkutils.h"
#include "PrivateServer.h"

#include "sdk/core/Features.h"
#include "sdk/game/mk12.h"
#include "sdk/patch/GamePatchManager.h"
#include "sdk/services/GameBuild.h"

HookMetadata::ServerProxyMode		HookMetadata::eServerProxyMode = HookMetadata::PROXY_NONE;

namespace PrivateServer {
	wchar_t** __fastcall OverrideGameEndpoint(MK12::JSONEndpointValue obj, wchar_t** EndpointAddress)
	{
		static wchar_t* cachedServerUrl = nullptr;
		static int cachedServerLen = 0;

		if (Features::IsHooked(Features::Id::PrivateServer) && !SettingsMgr->szServerUrl.empty())
		{
			if (!cachedServerUrl)
			{
				CPPython::string ServerUrl = SettingsMgr->szServerUrl;
				ServerUrl = ServerUrl.strip("/");

#pragma warning(push)
#pragma warning(disable: 4267)
				int StringLength = (ServerUrl.size() + 1) * 2;

				std::wstring wServerUrl = std::wstring(ServerUrl.begin(), ServerUrl.end());

				cachedServerUrl = new wchar_t[StringLength];
				memcpy(cachedServerUrl, wServerUrl.c_str(), StringLength);
				cachedServerLen = ServerUrl.size() + 1;
#pragma warning(pop)

				wprintf(L"Replacing endpoint with \"%s\"!\n", wServerUrl.c_str());
			}

			obj.ValuePointer = cachedServerUrl;
			obj.ValueLength = cachedServerLen;
			obj.ValueLength8BAligned = (obj.ValueLength + 7) & (~7);

			MK12::GetEndpointKeyValue(obj, EndpointAddress);
			return &obj.ValuePointer;
		}

		return MK12::GetEndpointKeyValue(obj, EndpointAddress);
	}

	bool OverrideGameEndpointsData()
	{
		printf("\n==OverrideGameEndpointsData==\n");

		if (SettingsMgr->szServerUrl.empty())
		{
			printfWarning("Server Url is empty or not specified. Skipping!");
			return false;
		}

		return GamePatcher->ProxyByPattern(PatternsMgr->pEndpointLoader, "EndpointLoader", 0x00,
			OverrideGameEndpoint, &MK12::GetEndpointKeyValue, PATCH_CALL);
	}

	bool IsGameOffline()
	{
		if (SettingsMgr->szServerUrl.empty() || !GameBuild::IsModifiedBuild())
			return false;

		// A modified exe has steam off so it won't work
		// An unmodified exe without it is a broken pattern
		return !PatternsMgr->pEndpointLoader.empty() && !GamePatcher->SearchPattern(PatternsMgr->pEndpointLoader);
	}

	bool Hook()
	{
		if (IsGameOffline())
		{
			HookMetadata::eServerProxyMode = HookMetadata::PROXY_GAME_OFFLINE;
			printfInfo(Show::Always, "[Private Server]::Game already offline");
			return true;
		}

		if (!OverrideGameEndpointsData())
			return false;

		HookMetadata::eServerProxyMode = HookMetadata::PROXY_CONFIG;
		printfInfo(Show::Always, "[Private Server]::%s", SettingsMgr->szServerUrl.c_str());
		return true;
	}
}
