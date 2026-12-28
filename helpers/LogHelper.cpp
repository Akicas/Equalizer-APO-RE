/*
    This file is part of EqualizerAPO, a system-wide equalizer.
    Copyright (C) 2012  Jonas Thedering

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
#include <cstdarg>
#include <mutex>
static std::recursive_mutex logMutex;
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "RegistryHelper.h"
#include "LogHelper.h"

using namespace std;

bool LogHelper::initialized = false;
wstring LogHelper::logPath;
bool LogHelper::enableTrace = false;
FILE* LogHelper::presetFP = NULL;
bool LogHelper::compact = false;
bool LogHelper::useConsoleColors = false;

void LogHelper::log(const char* file, int line, const void* caller, bool trace, const wchar_t* format, ...)
{
	std::lock_guard guard(logMutex);
	if (!initialized)
	{
		// Do not try to initialize again, even in case of error
		initialized = true;

		wchar_t temp[255];
		GetTempPathW(sizeof(temp) / sizeof(wchar_t), temp);

		logPath = temp;
		logPath += L"EqualizerAPO.log";

		try
		{
			if (RegistryHelper::readValue(APP_REGPATH, L"EnableTrace") != L"false")
				enableTrace = true;
		}
		catch (RegistryException e)
		{
			LogFStatic(L"%s", e.getMessage().c_str());
		}
	}

	if (trace && !enableTrace)
		return;

	FILE* fp;
	if (presetFP == NULL)
	{
		errno_t err = _wfopen_s(&fp, logPath.c_str(), L"at");
		if (err != 0)
			return;
	}
	else
	{
		fp = presetFP;
	}

	if (useConsoleColors)
	{
		HANDLE con = GetStdHandle(STD_OUTPUT_HANDLE);
		if (trace)
			SetConsoleTextAttribute(con, 2);// Set console color to green
		else
			SetConsoleTextAttribute(con, 12);// Set console color to red
	}

	if (!compact)
	{
		SYSTEMTIME ___st;
		GetLocalTime(&___st);
		DWORD threadId = GetCurrentThreadId();
		fwprintf(fp, L"%04d-%02d-%02d %02d:%02d:%02d.%03d %d %08X (%S:%d): ",
			___st.wYear, ___st.wMonth, ___st.wDay, ___st.wHour, ___st.wMinute, ___st.wSecond, ___st.wMilliseconds, threadId, (DWORD)(unsigned long long)caller, file, line);
	}

	if (trace)
		fwprintf(fp, L"(TRACE) ");

	va_list varArgs;
	va_start(varArgs, format);
	vfwprintf(fp, format, varArgs);
	va_end(varArgs);

	fwprintf(fp, L"\n");

	if (useConsoleColors)
	{
		HANDLE con = GetStdHandle(STD_OUTPUT_HANDLE);
		SetConsoleTextAttribute(con, 7); // Set console color to light grey (default)
	}

	if (presetFP == NULL)
		fclose(fp);
	else
		fflush(fp);
}

void LogHelper::reset()
{
	std::lock_guard guard(logMutex);
	initialized = false;
	logPath = L"";
	enableTrace = false;
}

void LogHelper::set(FILE* fp, bool enableTrace, bool compact, bool useConsoleColors)
{
	std::lock_guard guard(logMutex);
	LogHelper::initialized = true;

	LogHelper::presetFP = fp;
	LogHelper::enableTrace = enableTrace;
	LogHelper::compact = compact;
	LogHelper::useConsoleColors = useConsoleColors;
}

#include <atomic>
#include <cstdint>

namespace
{
	struct AsyncSlot
	{
		const char* file;
		int line;
		const void* caller;
		wchar_t message[256];
		std::atomic<uint32_t> state{0}; // empty, writing, ready
	};
	static_assert(std::atomic<uint32_t>::is_always_lock_free);
	AsyncSlot slots[64];
	std::atomic<uint32_t> dropped{0};
	std::atomic_flag draining = ATOMIC_FLAG_INIT;
}

void LogHelper::logAsync(const char* file, int line, const void* caller, const wchar_t* message)
{
	for (auto& slot : slots)
	{
		uint32_t empty = 0;
		if (!slot.state.compare_exchange_strong(empty, 1, std::memory_order_acquire))
			continue;
		slot.file = file; // static __FILE__ storage
		slot.line = line;
		slot.caller = caller;
		unsigned i = 0;
		if (message)
			for (; i < 255 && message[i]; ++i)
				slot.message[i] = message[i];
		slot.message[i] = 0;
		slot.state.store(2, std::memory_order_release);
		return;
	}
	dropped.fetch_add(1, std::memory_order_relaxed);
}

void LogHelper::flushAsync()
{
	if (draining.test_and_set(std::memory_order_acquire))
		return;
	struct Guard { ~Guard() { draining.clear(std::memory_order_release); } } guard;
	for (auto& slot : slots)
	{
		if (slot.state.load(std::memory_order_acquire) != 2)
			continue;
		log(slot.file, slot.line, slot.caller, false, L"%s", slot.message);
		slot.state.store(0, std::memory_order_release);
	}
	if (auto count = dropped.exchange(0))
		log(__FILE__, __LINE__, nullptr, false, L"Dropped %u audio diagnostics", count);
}
