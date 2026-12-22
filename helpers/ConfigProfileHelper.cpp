#include "stdafx.h"
#include "ConfigProfileHelper.h"
#include "RegistryHelper.h"
#include <filesystem>

using namespace std;

wstring ConfigProfile::root(const wstring& dir, bool capture, bool useRegistry)
{
	if (useRegistry)
	{
		const auto key = capture ? L"CaptureConfigPath" : L"PlaybackConfigPath";
		try
		{
			if (RegistryHelper::valueExists(APP_REGPATH, key))
			{
				auto path = RegistryHelper::readValue(APP_REGPATH, key);
				if (!path.empty())
					return (filesystem::path(dir) / path).wstring();
			}
		}
		catch (const RegistryException&) {}
	}
	return (filesystem::path(dir) / (capture ? L"capture_config.txt" : L"playback_config.txt")).wstring();
}

bool ConfigProfile::ensureDualConfigFiles(const wstring& dir, bool useRegistry)
{
	bool ok = true;
	for (bool capture : {false, true})
	{
		auto path = root(dir, capture, useRegistry);
		if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES)
			continue;
		std::error_code ec;
		filesystem::create_directories(filesystem::path(path).parent_path(), ec);
		auto legacy = filesystem::path(dir) / L"config.txt";
		if (!capture && GetFileAttributesW(legacy.c_str()) != INVALID_FILE_ATTRIBUTES)
		{
			if (!CopyFileW(legacy.c_str(), path.c_str(), TRUE))
				ok = false;
			continue;
		}
		HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
		if (file == INVALID_HANDLE_VALUE)
		{
			ok = false;
			continue;
		}
		string header = capture ? "# Capture - microphone pass-through\r\n" : "# Playback - pass-through\r\n";
		DWORD written;
		if (!WriteFile(file, header.data(), DWORD(header.size()), &written, nullptr) || written != header.size())
			ok = false;
		CloseHandle(file);
	}
	return ok;
}
