#include "StateFile.h"

#include "HookInfo.h"
#include "IniReader.h"
#include <Windows.h>
#include <string>
#include <vector>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

namespace StateFile {
	constexpr const char* OLD_MODS_FILE		= "MK12TTH_Mods.ini";
	constexpr const char* OLD_STATE_FILE	= "tt_state.ini";
	constexpr const char* FIRST_STATE_FILE	= "MK12TTH_State.ini";

	std::string ModFolder()
	{
		char path[MAX_PATH] = {};
		GetModuleFileNameA((HINSTANCE)&__ImageBase, path, MAX_PATH);
		std::string folder = path;
		return folder.substr(0, folder.find_last_of("\\/") + 1);
	}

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

	std::string MainIniPath()
	{
		char path[MAX_PATH] = {};
		GetModuleFileNameA((HINSTANCE)&__ImageBase, path, MAX_PATH);
		std::string ini = path;
		return ini.substr(0, ini.find_last_of('.')) + ".ini";
	}

	std::vector<std::string> ReadSection(const std::string& file, const char* section)
	{
		std::vector<char> buffer;
		DWORD length = IniReadSection(section, buffer, file.c_str());

		std::vector<std::string> lines;

		for (const char* line = buffer.data(); line < buffer.data() + length && *line; line += strlen(line) + 1)
			lines.push_back(line);

		return lines;
	}

	void MoveSection(const std::string& from, const char* fromSection, const std::string& to, const char* toSection)
	{
		std::vector<std::string> lines = ReadSection(from, fromSection);

		for (size_t i = 0; i < lines.size(); i++)
		{
			const std::string& line = lines[i];
			size_t equals = line.find('=');
			if (equals == std::string::npos)
				continue;

			std::string key = line.substr(0, equals);
			if (!IniHasKey(toSection, key.c_str(), to.c_str()))
				IniWriteSafe(toSection, key.c_str(), line.substr(equals + 1).c_str(), to.c_str());
		}
	}

	void Migrate()
	{
		std::string folder = ModFolder();
		std::string state = folder + FileName();

		std::string firstState = folder + FIRST_STATE_FILE;
		if (_stricmp(FileName(), FIRST_STATE_FILE) != 0 && GetFileAttributesA(state.c_str()) == INVALID_FILE_ATTRIBUTES && GetFileAttributesA(firstState.c_str()) != INVALID_FILE_ATTRIBUTES)
			CopyFileA(firstState.c_str(), state.c_str(), TRUE);

		std::string oldMods = folder + OLD_MODS_FILE;
		if (GetFileAttributesA(oldMods.c_str()) != INVALID_FILE_ATTRIBUTES)
		{
			MoveSection(oldMods, "Mods", state, MODS);
			DeleteFileA(oldMods.c_str());
		}

		std::string oldState = folder + OLD_STATE_FILE;
		if (GetFileAttributesA(oldState.c_str()) != INVALID_FILE_ATTRIBUTES)
		{
			MoveSection(oldState, "FirstRun", state, FIRST_RUN);
			DeleteFileA(oldState.c_str());
		}

		std::string mainIni = MainIniPath();
		if (!ReadSection(mainIni, "Mods").empty())
		{
			MoveSection(mainIni, "Mods", state, MODS);
			IniWriteSafe("Mods", nullptr, nullptr, mainIni.c_str());
		}
	}
}
