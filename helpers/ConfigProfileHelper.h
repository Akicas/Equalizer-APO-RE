#pragma once
#include <string>

namespace ConfigProfile
{
	std::wstring root(const std::wstring& dir, bool capture, bool useRegistry = false);
	bool ensureDualConfigFiles(const std::wstring& dir, bool useRegistry = false);
}
