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
#include <algorithm>
#include <fstream>
#include <filesystem>
#ifdef DEBUG
#include <stdlib.h>
#include <crtdbg.h>
#endif
#include <cstdio>
#define _USE_MATH_DEFINES
#include <cmath>
#include <string>
#include <vector>
#include <climits>
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#include <sndfile.h>
#include <tclap/CmdLine.h>

#include "version.h"
#include "FilterEngine.h"
#include "helpers/LogHelper.h"
#include "helpers/StringHelper.h"
#include "helpers/PrecisionTimer.h"
#include "helpers/MemoryHelper.h"

using namespace std;

// libsndfile can reduce info.frames to the available bytes on a truncated WAV.
static bool truncatedWave(const wstring& path)
{
	ifstream file(filesystem::path(path), ios::binary);
	char header[12];
	if (!file.read(header, sizeof(header)) || memcmp(header, "RIFF", 4) || memcmp(header + 8, "WAVE", 4))
		return false;
	uint32_t size;
	memcpy(&size, header + 4, sizeof(size));
	file.seekg(0, ios::end);
	return size != UINT32_MAX && file.tellg() < streamoff(size) + 8;
}

int wmain(int argc, wchar_t** wideArgs)
{
	vector<string> args(argc);
	vector<char*> argv(argc + 1);
	for (int i = 0; i < argc; ++i)
	{
		args[i] = StringHelper::toString(wideArgs[i], CP_UTF8);
		argv[i] = args[i].data();
	}
	try
	{
		stringstream versionStream;
		versionStream << MAJOR << "." << MINOR;
		if (REVISION != 0)
			versionStream << "." << REVISION;
		TCLAP::CmdLine cmd("Benchmark generates a linear sine sweep or reads from the given input file. "
			"It then filters the waveform using the Equalizer APO filter configuration "
			"and finally writes to the given file or into the user's temp directory.", ' ', versionStream.str());

		TCLAP::SwitchArg captureArg("", "capture", "Simulate a capture endpoint", cmd);
		TCLAP::ValueArg<string> dirArg("", "config-dir", "Profile directory", false, "", "directory", cmd);
		TCLAP::ValueArg<string> fileArg("", "config-file", "Explicit configuration file", false, "", "file", cmd);
		TCLAP::SwitchArg noPauseArg("", "nopause", "Do not wait for key press at the end", cmd);
		TCLAP::SwitchArg verboseArg("v", "verbose", "Print trace and error messages to console instead of logfile", cmd);
		TCLAP::ValueArg<string> guidArg("", "guid", "Endpoint GUID to use when parsing configuration (Default: <empty>)", false, "", "string", cmd);
		TCLAP::ValueArg<string> connectionnameArg("", "connectionname", "Connection name to use when parsing configuration (Default: File output)", false, "File output", "string", cmd);
		TCLAP::ValueArg<string> devicenameArg("", "devicename", "Device name to use when parsing configuration (Default: Benchmark)", false, "Benchmark", "string", cmd);
		TCLAP::ValueArg<unsigned> batchsizeArg("", "batchsize", "Number of frames processed in one batch (Default: 65536)", false, 65536, "integer", cmd);
		TCLAP::ValueArg<string> outputArg("o", "output", "File to write sound data to", false, "", "string", cmd);
		TCLAP::ValueArg<string> inputArg("i", "input", "File to load sound data from instead of generating sweep", false, "", "string", cmd);
		TCLAP::ValueArg<unsigned> rateArg("r", "rate", "Sample rate of generated sweep (Default: 44100)", false, 44100, "integer", cmd);
		TCLAP::ValueArg<float> toArg("t", "to", "End frequency of generated sweep in Hz (Default: 20000.0)", false, 20000.0f, "float", cmd);
		TCLAP::ValueArg<float> fromArg("f", "from", "Start frequency of generated sweep in Hz (Default: 0.1)", false, 1.0f, "float", cmd);
		TCLAP::ValueArg<float> lengthArg("l", "length", "Length of generated sweep in seconds (Default: 200.0)", false, 200.0f, "float", cmd);
		TCLAP::ValueArg<unsigned> channelArg("c", "channels", "Number of channels of generated sweep (Default: 2)", false, 2, "integer", cmd);

		// Retain the historical -f frequency option for numeric values.
		char fileOption[] = "--config-file";
		for (int i = 1; i + 1 < argc; ++i)
		{
			if (strcmp(argv[i], "-f") == 0)
			{
				char* end;
				strtod(argv[i + 1], &end);
				if (*end)
					argv[i] = fileOption;
			}
		}
		cmd.parse(argc, argv.data());
		auto config = StringHelper::toWString(dirArg.isSet() ? dirArg.getValue() : fileArg.getValue(), CP_UTF8);
		DWORD attrs = GetFileAttributesW(config.c_str());
		if ((dirArg.isSet() && fileArg.isSet()) || ((dirArg.isSet() || fileArg.isSet()) &&
			(attrs == INVALID_FILE_ATTRIBUTES || bool(attrs & FILE_ATTRIBUTE_DIRECTORY) != dirArg.isSet())))
		{
			fprintf(stderr, "Specify one existing configuration file or directory\n");
			return 2;
		}

		bool verbose = verboseArg.getValue();
		LogHelper::set(stderr, verbose, true, true);
#ifdef _DEBUG
		_CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
		// _CrtSetBreakAlloc(3318);
#endif

		unsigned sampleRate;
		unsigned channelCount;
		unsigned channelMask;
		unsigned frameCount;
		float length;
		std::vector<float> buf;
		if (batchsizeArg.getValue() == 0)
			return 2;

		if (REVISION == 0)
			printf("Benchmark %d.%d\n", MAJOR, MINOR);
		else
			printf("Benchmark %d.%d.%d\n", MAJOR, MINOR, REVISION);

		printf("Run \"%s -h\" to show usage info\n", argv[0]);
		printf("\n");

		wstring input = StringHelper::toWString(inputArg.getValue(), CP_UTF8);
		if (input != L"")
		{
			printf("Reading sound data from %ls\n", input.c_str());

			PrecisionTimer timer;
			timer.start();

			SF_INFO info = {};
			if (truncatedWave(input))
			{
				fprintf(stderr, "Audio read failed: truncated RIFF/WAVE file\n");
				return 1;
			}
			SNDFILE* inFile = sf_wchar_open(input.c_str(), SFM_READ, &info);
			if (inFile == NULL)
			{
				fprintf(stderr, "%s", sf_strerror(inFile));
				return 1;
			}

			if (info.samplerate <= 0 || info.channels <= 0 || info.frames <= 0 || info.frames > UINT_MAX)
			{
				sf_close(inFile);
				return 2;
			}
			sampleRate = info.samplerate;
			channelCount = info.channels;
			channelMask = 0;
			frameCount = (unsigned)info.frames;
			length = float(frameCount) / sampleRate;

			buf.resize(size_t(frameCount) * channelCount);

			sf_count_t numRead = 0;
			while (numRead < frameCount)
			{
				sf_count_t n = sf_readf_float(inFile, buf.data() + numRead * channelCount, frameCount - numRead);
				if (n <= 0)
				{
					fprintf(stderr, "Audio read failed: %s\n", sf_strerror(inFile));
					sf_close(inFile);
					return 1;
				}
				numRead += n;
			}

			sf_close(inFile);
			inFile = NULL;

			double readTime = timer.stop();
			printf("Reading input file took %g seconds\n", readTime);
		}
		else
		{
			sampleRate = rateArg.getValue();
			channelMask = 0;
			channelCount = channelArg.getValue();
			float sweepFrom = fromArg.getValue();
			float sweepTo = toArg.getValue();
			float sweepDiff = sweepTo - sweepFrom;
			length = lengthArg.getValue();
			const double frames = length * sampleRate;
			if (!sampleRate || !channelCount || !(frames >= 1 && frames <= UINT_MAX))
				return 2;
			frameCount = (unsigned)frames;

			printf("No input file given, so generating linear sine sweep from %g to %g Hz over %g seconds\n", sweepFrom, sweepTo, length);

			PrecisionTimer timer;
			timer.start();

			buf.resize(size_t(frameCount) * channelCount);
			for (size_t i = 0; i < frameCount; i++)
			{
				double t = i * 1.0 / sampleRate;
				float s = (float)sin(((sweepFrom + sweepDiff * (t / length) / 2) * t) * 2 * M_PI);

				for (unsigned j = 0; j < channelCount; j++)
					buf[i * channelCount + j] = s;
			}

			double genTime = timer.stop();
			printf("Generating sweep took %g seconds\n", genTime);
		}

		unsigned batchsize = batchsizeArg.getValue();

		std::vector<float> buf2(buf.size());

		PrecisionTimer timer;
		timer.start();
		{
			FilterEngine engine;
			wstring deviceName = StringHelper::toWString(devicenameArg.getValue(), CP_UTF8);
			wstring connectionName = StringHelper::toWString(connectionnameArg.getValue(), CP_UTF8);
			wstring deviceGuid = StringHelper::toWString(guidArg.getValue(), CP_UTF8);
			engine.setDeviceInfo(captureArg.getValue(), true, deviceName, connectionName, deviceGuid, deviceName + L" " + connectionName + L" " + deviceGuid);
			engine.initialize((float)sampleRate, channelCount, channelCount, channelCount, channelMask, batchsize, config);

			double initTime = timer.stop();
			if (!verbose)
				printf("\nLoading configuration took %g ms\n", initTime * 1000.0);

			printf("\nProcessing %d frames from %d channel(s)\n", frameCount, channelCount);

			timer.start();

			for (size_t i = 0; i < frameCount; i += batchsize)
			{
				engine.process(buf2.data() + i * channelCount, buf.data() + i * channelCount, min(batchsize, frameCount - (unsigned)i));
			}

			double time = timer.stop();

			printf("%zu samples processed in %f seconds\n", buf.size(), time);
			printf("This is equivalent to %.2f%% CPU load (one core) when processing in real time\n", 100.0f * time / length);

			size_t clipCount = 0;
			float max = 0;
			for (size_t i = 0; i < buf.size(); i++)
			{
				float f = fabs(buf2[i]);
				if (!_finite(f))
				{
					fprintf(stderr, "Non-finite sample at %zu\n", i);
					return 1;
				}
				if (f > max)
					max = f;
				if (f > 1.0f)
					clipCount++;
			}

			printf("Max output level: %f (%f dB)", max, log10(max) * 20.0f);
			if (clipCount > 0)
				printf(" (%zu samples clipped!)", clipCount);
			printf("\n");

			wstring output = StringHelper::toWString(outputArg.getValue(), CP_UTF8);
			if (output == L"")
			{
				wchar_t temp[MAX_PATH + 1];
				DWORD lengthWritten = GetTempPathW(_countof(temp), temp);
				if (!lengthWritten || lengthWritten >= _countof(temp)) return 1;

				output = temp;
				output += L"testout.wav";
			}

			printf("\nWriting output to %ls\n", output.c_str());

			SF_INFO info = {frameCount, (int)sampleRate, (int)channelCount, SF_FORMAT_WAV | SF_FORMAT_PCM_16, 0};
			SNDFILE* outFile = sf_wchar_open(output.c_str(), SFM_WRITE, &info);
			if (outFile == NULL)
			{
				fprintf(stderr, "%s", sf_strerror(outFile));
				return 1;
			}

			for (float& v : buf2)
				v = std::clamp(v, -1.0f, 1.0f);
			sf_count_t numWritten = 0;
			while (numWritten < frameCount)
			{
				sf_count_t n = sf_writef_float(outFile, buf2.data() + numWritten * channelCount, frameCount - numWritten);
				if (n <= 0)
				{
					fprintf(stderr, "Audio write failed: %s\n", sf_strerror(outFile));
					sf_close(outFile);
					return 1;
				}
				numWritten += n;
			}

			if (sf_close(outFile) != 0)
			{
				fprintf(stderr, "Failed to close output file\n");
				return 1;
			}
			outFile = NULL;
		}

		if (!noPauseArg.getValue())
			system("pause");

		return 0;
	}
	catch (TCLAP::ArgException e)
	{
		printf("Error: %s for arg %s\n", e.error().c_str(), e.argId().c_str());
		return -1;
	}
}