#pragma once
#include <string>
#include <vector>

// Like ",".join() but with the Oxford Comma.
std::string JoinNames(const std::vector<std::string>& names);
std::wstring JoinNames(const std::vector<std::wstring>& names);

std::string Narrow(const std::wstring& text); // UTF-8
