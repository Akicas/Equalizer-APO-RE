/*
    This file is part of Equalizer APO, a system-wide equalizer.
    Copyright (C) 2017  Jonas Thedering

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

#include "stdafx.h"
#include <mutex>
#include <Shlwapi.h>
#include "RegistryHelper.h"
#include "LogHelper.h"
#include "VSTPluginLibrary.h"

using namespace std;

static std::mutex libraryMutex;
std::unordered_map<std::wstring, std::weak_ptr<VSTPluginLibrary>> VSTPluginLibrary::instanceMap;
std::wstring VSTPluginLibrary::defaultPluginPath;

std::shared_ptr<VSTPluginLibrary> VSTPluginLibrary::getInstance(const wstring& libPath)
{
	std::lock_guard<std::mutex> lock(libraryMutex);
	shared_ptr<VSTPluginLibrary> ptr;

	auto it = instanceMap.find(libPath);
	if (it != instanceMap.end())
	{
		weak_ptr<VSTPluginLibrary> instance = it->second;
		ptr = instance.lock();
	}

	if (ptr == NULL)
	{
		ptr = shared_ptr<VSTPluginLibrary>(new VSTPluginLibrary(libPath));
		instanceMap[libPath] = ptr;
	}

	return ptr;
}

wstring VSTPluginLibrary::getDefaultPluginPath()
{
	std::lock_guard<std::mutex> lock(libraryMutex);
	if (defaultPluginPath == L"")
	{
		wstring installPath;
		try
		{
			installPath = RegistryHelper::readValue(APP_REGPATH, L"InstallPath");
		}
		catch (const RegistryException&)
		{
			wchar_t modulePath[MAX_PATH] = {};
			DWORD len = GetModuleFileNameW(NULL, modulePath, ARRAYSIZE(modulePath));
			if (len > 0 && len < ARRAYSIZE(modulePath))
			{
				PathRemoveFileSpecW(modulePath);
				installPath = modulePath;
			}
		}
		defaultPluginPath = installPath + L"\\VSTPlugins";
	}

	return defaultPluginPath;
}

std::wstring VSTPluginLibrary::getLibPath()
{
	return libPath;
}

bool VSTPluginLibrary::loadFunctions()
{
	VSTPluginMain = (vstPluginMain)GetProcAddress(module, "VSTPluginMain");

	return VSTPluginMain != NULL;
}

VSTPluginLibrary::VSTPluginLibrary(const wstring& libPath)
	: libPath(libPath)
{
}
