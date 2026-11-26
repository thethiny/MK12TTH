#pragma once
#include <string>
#include <vector>

// File list of a .pak or .utoc, lowercase, no "../../../"
namespace PakContents {
	struct Listing {
		bool						bRead = false; // Missing, encrypted, or unknown
		std::vector<std::wstring>	Files;
	};

	Listing ReadPak(const std::wstring& Path);
	Listing ReadUtoc(const std::wstring& Path);
}
