/*
    This file is part of EqualizerAPO, a system-wide equalizer.
    Copyright (C) 2014  Jonas Thedering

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
#define _USE_MATH_DEFINES
#include <cmath>
#include <immintrin.h>
#include <filesystem>
#include "helpers/ConfigProfileHelper.h"
#include <sstream>
#include <fstream>
#include <algorithm>
#include <exception>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <Shlwapi.h>
#include <Ks.h>
#include <KsMedia.h>
#include <mpParser.h>
#include <mpPackageCommon.h>
#include <mpPackageNonCmplx.h>
#include <mpPackageStr.h>
#include <mpPackageMatrix.h>

#include "helpers/RegistryHelper.h"
#include "helpers/StringHelper.h"
#include "helpers/LogHelper.h"
#include "helpers/MemoryHelper.h"
#include "helpers/ChannelHelper.h"
#include "FilterEngine.h"
#include "filters/ExpressionFilterFactory.h"
#include "filters/DeviceFilterFactory.h"
#include "filters/StageFilterFactory.h"
#include "filters/IfFilterFactory.h"
#include "filters/ChannelFilterFactory.h"
#include "filters/BiQuadFilterFactory.h"
#include "filters/IIRFilterFactory.h"
#include "filters/PreampFilterFactory.h"
#include "filters/CompanderFilterFactory.h"
#include "filters/LiveprogFilterFactory.h"
#include "filters/SoundstageWidenessFilterFactory.h"
#include "filters/DelayFilterFactory.h"
#include "filters/CopyFilterFactory.h"
#include "filters/IncludeFilterFactory.h"
#include "filters/ConvolutionFilterFactory.h"
#include "filters/GraphicEQFilterFactory.h"
#include "filters/VSTPluginFilterFactory.h"
#include "filters/loudnessCorrection/LoudnessCorrectionFilterFactory.h"

using namespace std;
using namespace mup;

FilterEngine::FilterEngine()
	: parser(0)
{
	preMix = false;
	capture = false;
	postMixInstalled = true;
	inputChannelCount = 0;
	lastInputWasSilent = false;
	threadHandle = NULL;
	currentConfig = NULL;
	nextConfig = NULL;
	previousConfig = NULL;
	transitionCounter = 0;
	InitializeCriticalSection(&loadSection);
	loadSemaphore = CreateSemaphore(NULL, 1, 1, NULL);
	parser = new ParserX();
	parser->EnableAutoCreateVar(true);

	factories.push_back(new DeviceFilterFactory());
	factories.push_back(new IfFilterFactory());
	factories.push_back(new ExpressionFilterFactory());
	factories.push_back(new IncludeFilterFactory());
	factories.push_back(new StageFilterFactory());
	factories.push_back(new ChannelFilterFactory());
	factories.push_back(new IIRFilterFactory());
	factories.push_back(new BiQuadFilterFactory());
	factories.push_back(new PreampFilterFactory());
	factories.push_back(new CompanderFilterFactory());
	factories.push_back(new LiveprogFilterFactory());
	factories.push_back(new SoundstageWidenessFilterFactory());
	factories.push_back(new DelayFilterFactory());
	factories.push_back(new CopyFilterFactory());
	factories.push_back(new ConvolutionFilterFactory());
	factories.push_back(new GraphicEQFilterFactory());
	factories.push_back(new VSTPluginFilterFactory());
	factories.push_back(new LoudnessCorrectionFilterFactory());
}

FilterEngine::~FilterEngine()
{
	stopWatching();
	cleanupConfigurations();

	for (vector<IFilterFactory*>::iterator it = factories.begin(); it != factories.end(); it++)
		delete *it;

	delete parser;
	CloseHandle(loadSemaphore);
	DeleteCriticalSection(&loadSection);
}

void FilterEngine::setPreMix(bool preMix)
{
	this->preMix = preMix;
}

void FilterEngine::setDeviceInfo(bool capture, bool postMixInstalled, const wstring& deviceName, const wstring& connectionName, const wstring& deviceGuid, const wstring& deviceString)
{
	this->capture = capture;
	this->postMixInstalled = postMixInstalled;
	this->deviceName = deviceName;
	this->connectionName = connectionName;
	this->deviceGuid = deviceGuid;
	this->deviceString = deviceString;
}

void FilterEngine::stopWatching()
{
	if (!threadHandle)
		return;
	SetEvent(shutdownEvent);
	WaitForSingleObject(threadHandle, INFINITE);
	CloseHandle(shutdownEvent);
	CloseHandle(threadHandle);
	threadHandle = nullptr;
	// A queued transition may have consumed the semaphore before reinitialization.
	if (nextConfig.load())
		ReleaseSemaphore(loadSemaphore, 1, nullptr);
}

void FilterEngine::initialize(float sampleRate, unsigned inputChannelCount, unsigned realChannelCount, unsigned outputChannelCount, unsigned channelMask, unsigned maxFrameCount, const wstring& customPath)
{
	stopWatching();
	EnterCriticalSection(&loadSection);
	cleanupConfigurations();
	reloadCount = 0;

	this->sampleRate = sampleRate;
	this->inputChannelCount = inputChannelCount;
	this->realChannelCount = realChannelCount;
	this->outputChannelCount = outputChannelCount;
	this->maxFrameCount = maxFrameCount;
	inputSlice.resize(realChannelCount);
	outputSlice.resize(outputChannelCount);
	this->transitionCounter = 0;
	this->transitionLength = (std::max)(1u, (unsigned)(sampleRate / 100));

	unsigned deviceChannelCount;
	if (capture)
		deviceChannelCount = inputChannelCount;
	else
		deviceChannelCount = outputChannelCount;

	if (channelMask == 0)
		channelMask = ChannelHelper::getDefaultChannelMask(deviceChannelCount);

	this->channelMask = channelMask;

	vector<wstring> channelNames = ChannelHelper::getChannelNames(deviceChannelCount, channelMask);
	TraceF(L"%d channels for this device: %s", deviceChannelCount, StringHelper::join(channelNames, L" ").c_str());

	// Explicit configurations work without an installed APO.
	sourcePath.clear();
	if (!passThrough && customPath.empty())
	{
		try
		{
			configPath = RegistryHelper::readValue(APP_REGPATH, L"ConfigPath");
		}
		catch (RegistryException e)
		{
			LogF(L"Can't read config path because of: %s", e.getMessage().c_str());
			configPath.clear();
		}
	}

	parser->ClearConst();
	parser->ClearFun();
	parser->ClearInfixOprt();
	parser->ClearOprt();
	parser->ClearPostfixOprt();
	parser->AddPackage(PackageCommon::Instance());
	parser->AddPackage(PackageNonCmplx::Instance());
	parser->AddPackage(PackageStr::Instance());
	parser->AddPackage(PackageMatrix::Instance());

	for (vector<IFilterFactory*>::const_iterator it = factories.cbegin(); it != factories.cend(); it++)
	{
		IFilterFactory* factory = *it;
		factory->initialize(this);
	}

	loadConfig(customPath);
	if (!passThrough && !configPath.empty() && (customPath.empty() || watchCustomDirectory))
	{
		shutdownEvent = CreateEventW(nullptr, true, false, nullptr);
		if (shutdownEvent)
		{
			threadHandle = CreateThread(nullptr, 0, notificationThread, this, 0, nullptr);
			if (!threadHandle)
				CloseHandle(shutdownEvent);
		}
		if (!threadHandle)
			LogF(L"Unable to watch %s", configPath.c_str());
	}
	LeaveCriticalSection(&loadSection);
}

void FilterEngine::loadConfig(const wstring& customPath)
{
	EnterCriticalSection(&loadSection);
	timer.start();
	if (previousConfig != NULL)
	{
		previousConfig->~FilterConfiguration();
		MemoryHelper::free(previousConfig);
		previousConfig = NULL;
	}

	allChannelNames = ChannelHelper::getChannelNames(max(realChannelCount, outputChannelCount), channelMask);

	currentChannelNames = allChannelNames;
	lastChannelNames.clear();
	lastNewChannelNames.clear();
	watchRegistryKeys.clear();
	{
		lock_guard<mutex> lock(filesMutex);
		watchedFiles.clear();
	}
	parser->ClearVar();

	for (vector<IFilterFactory*>::const_iterator it = factories.cbegin(); it != factories.cend(); it++)
	{
		IFilterFactory* factory = *it;
		vector<IFilter*> newFilters = factory->startOfConfiguration();
		if (!newFilters.empty())
			addFilters(newFilters);
	}

	if (!customPath.empty())
	{
		sourcePath = customPath;
		sourceIsDirectory = PathIsDirectoryW(sourcePath.c_str()) != FALSE;
	}
	if (!passThrough && !sourcePath.empty() && !sourceIsDirectory)
	{
		configPath = filesystem::path(sourcePath).parent_path().wstring();
		loadConfigFile(sourcePath);
	}
	else if (!passThrough && (!sourcePath.empty() || !configPath.empty()))
	{
		if (!sourcePath.empty())
			configPath = sourcePath;
		auto root = ConfigProfile::root(configPath, capture, sourcePath.empty());
		watchFile(root);
		if (!capture && !fingerprint(root).exists)
		{
			auto legacy = (filesystem::path(configPath) / L"config.txt").wstring();
			watchFile(legacy);
			if (fingerprint(legacy).exists)
			{
				TraceF(L"Playback root missing, falling back to legacy %s", legacy.c_str());
				root = legacy;
			}
		}
		if (fingerprint(root).exists)
			loadConfigFile(root);
		else
			TraceF(L"Missing root %s, using pass-through", root.c_str());
	}

	for (vector<IFilterFactory*>::const_iterator it = factories.cbegin(); it != factories.cend(); it++)
	{
		IFilterFactory* factory = *it;
		vector<IFilter*> newFilters = factory->endOfConfiguration();
		if (!newFilters.empty())
			addFilters(newFilters);
	}

	void* mem = MemoryHelper::alloc(sizeof(FilterConfiguration));
	FilterConfiguration* config = new(mem) FilterConfiguration(this, filterInfos, (unsigned)allChannelNames.size());

	filterInfos.clear();

	double loadTime = timer.stop();
	TraceF(L"Finished loading configuration after %lf milliseconds", loadTime * 1000.0);

	if (currentConfig == NULL)
		currentConfig = config;
	else
	{
		nextConfig = config;
		++reloadCount;
	}

	LeaveCriticalSection(&loadSection);
}

void FilterEngine::loadConfigFile(const wstring& path)
{
	watchFile(path);
	TraceF(L"Loading configuration from %s", path.c_str());

	HANDLE hFile = INVALID_HANDLE_VALUE;
	for (unsigned retry = 0; hFile == INVALID_HANDLE_VALUE; ++retry)
	{
		hFile = CreateFile(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		if (hFile == INVALID_HANDLE_VALUE)
		{
			DWORD error = GetLastError();
			if (error != ERROR_SHARING_VIOLATION || retry >= 100)
			{
				LogF(L"Error while reading configuration file %s: %s", path.c_str(), StringHelper::getSystemErrorString(error).c_str());
				return;
			}

			// file is being written, so wait
			Sleep(1);
		}
	}

	stringstream inputStream;

	char buf[8192];
	unsigned long bytesRead = -1;
	while (ReadFile(hFile, buf, sizeof(buf), &bytesRead, NULL) && bytesRead != 0)
	{
		inputStream.write(buf, bytesRead);
	}

	CloseHandle(hFile);

	inputStream.seekg(0);

	vector<wstring> savedChannelNames = currentChannelNames;

	for (vector<IFilterFactory*>::const_iterator it = factories.cbegin(); it != factories.cend(); it++)
	{
		IFilterFactory* factory = *it;
		vector<IFilter*> newFilters = factory->startOfFile(path);
		if (!newFilters.empty())
			addFilters(newFilters);
	}

	bool firstLine = true;
	while (inputStream.good())
	{
		string encodedLine;
		getline(inputStream, encodedLine);
		if (firstLine && encodedLine.compare(0, 3, "\xEF\xBB\xBF") == 0)
			encodedLine.erase(0, 3);
		firstLine = false;
		if (encodedLine.size() > 0 && encodedLine[encodedLine.size() - 1] == '\r')
			encodedLine.resize(encodedLine.size() - 1);

		wstring line = StringHelper::toWString(encodedLine, CP_UTF8);
		if (line.find(L'\uFFFD') != -1)
			line = StringHelper::toWString(encodedLine, CP_ACP);

		size_t pos = line.find(L':');
		if (pos != -1)
		{
			wstring key = line.substr(0, pos);
			wstring value = line.substr(pos + 1);

			// allow to use indentation
			key = StringHelper::trim(key);

			for (vector<IFilterFactory*>::const_iterator it = factories.cbegin(); it != factories.cend(); it++)
			{
				IFilterFactory* factory = *it;

				vector<IFilter*> newFilters;
				try
				{
					newFilters = factory->createFilter(path, key, value);
				}
				catch (const exception& e)
				{
					LogF(L"%S", e.what());
				}

				if (key == L"")
					break;
				if (!newFilters.empty())
				{
					addFilters(newFilters);
					break;
				}
			}
		}
	}

	for (vector<IFilterFactory*>::const_iterator it = factories.cbegin(); it != factories.cend(); it++)
	{
		IFilterFactory* factory = *it;
		vector<IFilter*> newFilters = factory->endOfFile(path);
		if (!newFilters.empty())
			addFilters(newFilters);
	}

	// restore channels selected in outer configuration file
	currentChannelNames = savedChannelNames;
}

FilterEngine::Fingerprint FilterEngine::fingerprint(const wstring& path)
{
	WIN32_FILE_ATTRIBUTE_DATA data{};
	if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data))
		return {};
	return {true, (ULONGLONG(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime,
		(ULONGLONG(data.nFileSizeHigh) << 32) | data.nFileSizeLow};
}

void FilterEngine::watchFile(const wstring& path)
{
	lock_guard<mutex> lock(filesMutex);
	watchedFiles.emplace(path, fingerprint(path));
}

bool FilterEngine::hasWatchedFilesChanged()
{
	lock_guard<mutex> lock(filesMutex);
	for (const auto& [path, old] : watchedFiles)
	{
		auto now = fingerprint(path);
		if (now.exists != old.exists || now.time != old.time || now.size != old.size)
			return true;
	}
	return false;
}

void FilterEngine::watchRegistryKey(const std::wstring& key)
{
	watchRegistryKeys.insert(key);
}

#pragma AVRT_CODE_BEGIN
namespace
{
	struct AudioScope
	{
		unsigned csr = _mm_getcsr();
		float* interleaved = nullptr;
		float** planar = nullptr;
		unsigned channels, frames;

		AudioScope(float* out, unsigned c, unsigned n) : interleaved(out), channels(c), frames(n) { enable(); }
		AudioScope(float** out, unsigned c, unsigned n) : planar(out), channels(c), frames(n) { enable(); }
		void enable()
		{
			_mm_setcsr(csr | _MM_FLUSH_ZERO_ON | _MM_DENORMALS_ZERO_ON);
		}
		static void sanitize(float* samples, unsigned count)
		{
			for (unsigned i = 0; i < count; ++i)
				if (!std::isfinite(samples[i]))
					samples[i] = 0;
		}
		~AudioScope()
		{
			if (planar)
				for (unsigned c = 0; c < channels; ++c)
					sanitize(planar[c], frames);
			else
				sanitize(interleaved, channels * frames);
			_mm_setcsr(csr);
		}
	};
}

void FilterEngine::process(float* output, float* input, unsigned frameCount)
{
	if (!frameCount) return;
	// Bound each read/write to the capacity of FilterConfiguration's planes.
	if (maxFrameCount && frameCount > maxFrameCount)
	{
		for (unsigned pos = 0; pos < frameCount;)
		{
			unsigned n = (std::min)(frameCount - pos, maxFrameCount);
			process(output + size_t(pos) * outputChannelCount, input + size_t(pos) * realChannelCount, n);
			pos += n;
		}
		return;
	}
	AudioScope scope(output, outputChannelCount, frameCount);
	auto pending = nextConfig.load();
	if (currentConfig->isEmpty() && pending == NULL)
	{
		// avoid (de-)interleaving cost if no processing will happen anyway
		if (realChannelCount == outputChannelCount)
		{
			if (input != output)
				memcpy(output, input, outputChannelCount * frameCount * sizeof(float));

			return;
		}
	}

	currentConfig->read(input, frameCount);
	currentConfig->process(frameCount);

	if (pending != NULL)
	{
		pending->read(input, frameCount);
		pending->process(frameCount);
		transitionCounter = currentConfig->doTransition(pending, frameCount, transitionCounter, transitionLength);
	}

	currentConfig->write(output, frameCount);

	if (pending != NULL && transitionCounter >= transitionLength)
	{
		previousConfig = currentConfig;
		currentConfig = pending;
		nextConfig = nullptr;
		transitionCounter = 0;
		ReleaseSemaphore(loadSemaphore, 1, NULL);
	}
}

void FilterEngine::process(float** output, float** input, unsigned frameCount)
{
	if (!frameCount) return;
	// Bound each read/write to the capacity of FilterConfiguration's planes.
	if (maxFrameCount && frameCount > maxFrameCount)
	{
		for (unsigned pos = 0; pos < frameCount;)
		{
			unsigned n = (std::min)(frameCount - pos, maxFrameCount);
			for (unsigned c = 0; c < realChannelCount; ++c)
				inputSlice[c] = input[c] + pos;
			for (unsigned c = 0; c < outputChannelCount; ++c)
				outputSlice[c] = output[c] + pos;
			process(outputSlice.data(), inputSlice.data(), n);
			pos += n;
		}
		return;
	}
	AudioScope scope(output, outputChannelCount, frameCount);
	auto pending = nextConfig.load();
	if (currentConfig->isEmpty() && pending == NULL)
	{
		// avoid double copying cost if no processing will happen anyway
		if (realChannelCount == outputChannelCount)
		{
			if (input != output)
			{
				for (unsigned c = 0; c < realChannelCount; c++)
					memcpy(output[c], input[c], frameCount * sizeof(float));
			}

			return;
		}
	}

	currentConfig->read(input, frameCount);
	currentConfig->process(frameCount);

	if (pending != NULL)
	{
		pending->read(input, frameCount);
		pending->process(frameCount);
		transitionCounter = currentConfig->doTransition(pending, frameCount, transitionCounter, transitionLength);
	}

	currentConfig->write(output, frameCount);

	if (pending != NULL && transitionCounter >= transitionLength)
	{
		previousConfig = currentConfig;
		currentConfig = pending;
		nextConfig = nullptr;
		transitionCounter = 0;
		ReleaseSemaphore(loadSemaphore, 1, NULL);
	}
}
#pragma AVRT_CODE_END

void FilterEngine::addFilters(vector<IFilter*> filters)
{
	for (vector<IFilter*>::iterator it = filters.begin(); it != filters.end(); it++)
	{
		IFilter* filter = *it;
		if (capture ? !filter->supportsCapture() : !filter->supportsPlayback())
		{
			TraceF(L"Skipping unsupported filter for %s", capture ? L"Capture" : L"Playback");
			filter->~IFilter();
			MemoryHelper::free(filter);
			continue;
		}
		FilterInfo* filterInfo = (FilterInfo*)MemoryHelper::alloc(sizeof(FilterInfo));
		filterInfo->filter = filter;
		filterInfo->inPlace = filter->getInPlace();
		vector<wstring> savedChannelNames = currentChannelNames;
		bool allChannels = filter->getAllChannels();
		if (allChannels)
			currentChannelNames = allChannelNames;

		if (lastChannelNames == currentChannelNames)
		{
			filterInfo->inChannelCount = 0;
			filterInfo->inChannels = NULL;
		}
		else
		{
			filterInfo->inChannelCount = currentChannelNames.size();
			filterInfo->inChannels = (size_t*)MemoryHelper::alloc(filterInfo->inChannelCount * sizeof(size_t));

			size_t c = 0;
			for (vector<wstring>::iterator it2 = currentChannelNames.begin(); it2 != currentChannelNames.end(); it2++)
			{
				vector<wstring>::iterator pos = find(allChannelNames.begin(), allChannelNames.end(), *it2);
				filterInfo->inChannels[c++] = pos - allChannelNames.begin();
			}
		}

		lastChannelNames = currentChannelNames;

		vector<wstring> newChannelNames = filter->initialize(sampleRate, maxFrameCount, currentChannelNames);

		if (filterInfo->inPlace && lastInPlace && lastNewChannelNames == newChannelNames)
		{
			filterInfo->outChannelCount = 0;
			filterInfo->outChannels = NULL;
		}
		else
		{
			filterInfo->outChannelCount = newChannelNames.size();
			filterInfo->outChannels = (size_t*)MemoryHelper::alloc(filterInfo->outChannelCount * sizeof(size_t));

			size_t c = 0;
			for (vector<wstring>::iterator it2 = newChannelNames.begin(); it2 != newChannelNames.end(); it2++)
			{
				vector<wstring>::iterator pos = find(allChannelNames.begin(), allChannelNames.end(), *it2);
				if (pos == allChannelNames.end())
				{
					filterInfo->outChannels[c++] = allChannelNames.size();
					allChannelNames.push_back(*it2);
				}
				else
				{
					filterInfo->outChannels[c++] = pos - allChannelNames.begin();
				}
			}
		}

		lastNewChannelNames = newChannelNames;
		lastInPlace = filterInfo->inPlace;
		if (!lastInPlace)
			swap(lastChannelNames, lastNewChannelNames);

		filterInfos.push_back(filterInfo);

		if (filter->getSelectChannels())
			currentChannelNames = newChannelNames;
		else
			currentChannelNames = savedChannelNames;
	}
}

void FilterEngine::cleanupConfigurations()
{
	if (currentConfig != NULL)
	{
		currentConfig->~FilterConfiguration();
		MemoryHelper::free(currentConfig);
		currentConfig = NULL;
	}

	if (auto pending = nextConfig.exchange(nullptr))
	{
		pending->~FilterConfiguration();
		MemoryHelper::free(pending);
	}

	if (previousConfig != NULL)
	{
		previousConfig->~FilterConfiguration();
		MemoryHelper::free(previousConfig);
		previousConfig = NULL;
	}
}

unsigned long __stdcall FilterEngine::notificationThread(void* parameter)
{
	FilterEngine* engine = (FilterEngine*)parameter;

	HANDLE notificationHandle = FindFirstChangeNotificationW(engine->configPath.c_str(), true, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE);
	if (notificationHandle == INVALID_HANDLE_VALUE)
		notificationHandle = NULL;

	HANDLE registryEvent = CreateEventW(NULL, true, false, NULL);

	HANDLE handles[3] = {engine->shutdownEvent, registryEvent, notificationHandle};
	while (true)
	{
		vector<HKEY> keyHandles;
		for (auto it = engine->watchRegistryKeys.begin(); it != engine->watchRegistryKeys.end(); it++)
		{
			try
			{
				HKEY keyHandle = RegistryHelper::openKey(*it, KEY_NOTIFY | KEY_WOW64_64KEY);
				keyHandles.push_back(keyHandle);
				RegNotifyChangeKeyValue(keyHandle, false, REG_NOTIFY_CHANGE_LAST_SET, registryEvent, true);
			}
			catch (RegistryException e)
			{
				LogFStatic(L"%s", e.getMessage().c_str());
			}
		}

		// Keep registry handles armed across unrelated filesystem events.
		// Poll also covers external dependencies and changes during rearming.
		DWORD event;
		for (;;)
		{
			event = WaitForMultipleObjects(notificationHandle ? 3 : 2, handles, false, 500);
			if (event == WAIT_OBJECT_0 || event == WAIT_OBJECT_0 + 1 || event == WAIT_FAILED)
				break;
			if (event == WAIT_OBJECT_0 + 2)
			{
				FindNextChangeNotification(notificationHandle);
				Sleep(10);
			}
			if (engine->hasWatchedFilesChanged())
				break;
		}
		for (auto key : keyHandles)
			RegCloseKey(key);
		if (event == WAIT_OBJECT_0 || event == WAIT_FAILED)
			break;
		ResetEvent(registryEvent);
		HANDLE ready[] = {engine->shutdownEvent, engine->loadSemaphore};
		if (WaitForMultipleObjects(2, ready, false, INFINITE) != WAIT_OBJECT_0 + 1)
			break;
		engine->loadConfig();
	}

	if (notificationHandle)
		FindCloseChangeNotification(notificationHandle);
	CloseHandle(registryEvent);

	return 0;
}
