#include "StateFile.h"

#include "HookInfo.h"
#include <Windows.h>
#include <string>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

namespace StateFile {
	const char* FileName()
	{
		static std::string name;
		if (name.empty() && HookInfo.szStateFile)
			name = HookInfo.szStateFile;

		if (name.empty())
		{
			char path[MAX_PATH] = {};
			GetModuleFileNameA((HINSTANCE)&__ImageBase, path, MAX_PATH);
			std::string module = path;
			module = module.substr(module.find_last_of("\\/") + 1);

			WIN32_FIND_DATAA found = {};
			HANDLE find = FindFirstFileA(path, &found);
			if (find != INVALID_HANDLE_VALUE)
			{
				module = found.cFileName;
				FindClose(find);
			}

			name = module.substr(0, module.find_last_of('.')) + "_State.ini";
		}

		return name.c_str();
	}
}
