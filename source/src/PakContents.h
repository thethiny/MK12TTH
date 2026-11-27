#pragma once
#include <string>
#include <vector>

// File list of a .pak or .utoc, lowercase, no "../../../"
namespace PakContents {
	struct PakListing {
		bool						isRead = false; // Missing, encrypted, or unknown
		std::vector<std::wstring>	files;
	};

	PakListing ReadPak(const std::wstring& path);
	PakListing ReadUtoc(const std::wstring& path);
}
