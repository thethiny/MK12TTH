#pragma once

namespace PrivateServer {
	bool Hook();
}

namespace HookMetadata {
	enum ServerProxyMode {
		PROXY_NONE,
		PROXY_CONFIG,
		PROXY_CURL,
		PROXY_GAME_OFFLINE
	};
	extern ServerProxyMode		eServerProxyMode;
}
