/*
	This file is part of EqualizerAPO, a system-wide equalizer.
	Copyright (C) 2015  Jonas Thedering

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
#include <cmath>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#include <sndfile.h>
#include <fftw3.h>

#include "helpers/LogHelper.h"
#include <memory>
#include <algorithm>
#include "ConvolutionFilter.h"

using namespace std;

ConvolutionFilter::ConvolutionFilter(wstring filename, ConvolutionMode mode, TrueStereoLayout layout)
	: filename(std::move(filename)), mode(mode), layout(layout)
{
}

ConvolutionFilter::~ConvolutionFilter()
{
	cleanup();
}

void ConvolutionFilter::cleanup()
{
	for (auto& filter : filters)
		hcCloseSingle(&filter);
	filters.clear();
	filled = 0;
	matrix = false;
}

vector<wstring> ConvolutionFilter::initialize(float rate, unsigned maximum, vector<wstring> names)
{
	cleanup();
	sampleRate = rate;
	channelCount = (unsigned)names.size();
	// HybridConv's SSE loop requires a multiple of four bins before Nyquist.
	blockSize = (maximum + 3u) & ~3u;
	if (blockSize && channelCount)
	{
		initializeFilters(blockSize);
		staging.resize(size_t(matrix ? 2 : channelCount) * blockSize);
		scratch.resize(blockSize);
	}
	return names;
}

#pragma AVRT_CODE_BEGIN
// Preview a zero-padded prefix without advancing the overlap or partition ring.
// Only partition zero of this input can contribute to the current output.
static void preview(HConvSingle& f, float* result)
{
	for (int k = 0; k <= f.framelength; ++k)
	{
		float a = f.in_freq_real[k], b = f.in_freq_imag[k];
		float c = f.filterbuf_freq_real[0][k], d = f.filterbuf_freq_imag[0][k];
		f.dft_freq[k][0] = f.mixbuf_freq_real[f.mixpos][k] + (a*c - b*d);
		f.dft_freq[k][1] = f.mixbuf_freq_imag[f.mixpos][k] + (a*d + b*c);
	}
	fftwf_execute(f.ifft);
	for (int i = 0; i < f.framelength; ++i)
		result[i] = f.dft_time[i] + f.history_time[i];
}

void ConvolutionFilter::process(float** output, float** input, unsigned frameCount)
{
	unsigned active = filters.empty() ? 0 : matrix ? 2 : channelCount;
	for (unsigned c = active; c < channelCount; ++c)
		if (output[c] != input[c])
			copy_n(input[c], frameCount, output[c]);
	if (!active)
		return;

	for (unsigned pos = 0; pos < frameCount;)
	{
		unsigned n = (min)(blockSize - filled, frameCount - pos);
		unsigned end = filled + n;
		for (unsigned c = 0; c < active; ++c)
		{
			float* plane = staging.data() + size_t(c) * blockSize;
			copy_n(input[c] + pos, n, plane + filled);
			fill(plane + end, plane + blockSize, 0.f);
		}
		// Canonical route order LL, LR, RL, RR. Both inputs are now safe to overwrite.
		for (unsigned route = 0; route < filters.size(); ++route)
		{
			auto& f = filters[route];
			unsigned src = matrix ? route / 2 : route;
			float* dst = output[matrix ? route % 2 : route] + pos;
			hcPutSingle(&f, staging.data() + size_t(src) * blockSize);
			bool add = matrix && route >= 2;
			if (end == blockSize)
			{
				hcProcessSingle(&f);
				if (!filled && !add)
				{
					hcGetSingle(&f, dst);
					continue;
				}
				hcGetSingle(&f, scratch.data());
			}
			else
				preview(f, scratch.data());

			for (unsigned i = 0; i < n; ++i)
				dst[i] = (add ? dst[i] : 0.f) + scratch[filled + i];
		}
		filled = end == blockSize ? 0 : end;
		pos += n;
	}
}
#pragma AVRT_CODE_END

// Scatter each FIR coefficient through a Blackman-Harris windowed sinc.
// Unit area per source tap supplies the inverse rate-ratio gain correction,
// including for kernels truncated by the causal boundary at sample zero.
static vector<float> resample(const vector<float>& taps, double ratio)
{
	constexpr double pi = 3.141592653589793;
	double stretch = (max)(1., ratio);
	double radius = 48 * stretch;
	vector<double> sum(size_t(ceil(taps.size() * ratio + radius)));
	vector<double> kernel(size_t(ceil(2 * radius)) + 1);
	for (size_t i = 0; i < taps.size(); ++i)
	{
		if (taps[i] == 0)
			continue;
		double center = i * ratio;
		size_t first = size_t((max)(0., ceil(center - radius)));
		size_t last = size_t(floor(center + radius));
		double area = 0;
		for (size_t j = first; j <= last; ++j)
		{
			double x = pi * (j - center) / stretch;
			double w = x / 48;
			double window = .35875 + .48829*cos(w) + .14128*cos(2*w) + .01168*cos(3*w);
			kernel[j-first] = window * (x == 0 ? 1 : sin(x)/x);
			area += kernel[j-first];
		}
		double scale = taps[i] / area;
		for (size_t j = first; j <= last; ++j)
			sum[j] += scale * kernel[j-first];
	}
	vector<float> result(sum.size());
	transform(sum.begin(), sum.end(), result.begin(), [](double value) { return float(value); });
	return result;
}

void ConvolutionFilter::initializeFilters(unsigned frameCount)
{
	SF_INFO info = {};
	unique_ptr<SNDFILE, decltype(&sf_close)> file(sf_wchar_open(filename.c_str(), SFM_READ, &info), sf_close);
	if (!file || info.channels <= 0 || info.samplerate <= 0 || info.frames <= 0 ||
		info.frames > INT_MAX / info.channels)
	{
		LogF(L"Cannot load impulse response: %s", filename.c_str());
		return;
	}
	double ratio = double(sampleRate) / info.samplerate;
	if (ratio <= 0 || (info.frames + 49.) * (max)(1., ratio) + frameCount > INT_MAX)
	{
		LogF(L"Invalid impulse response length: %s", filename.c_str());
		return;
	}
	vector<float> data(size_t(info.frames) * info.channels);
	if (sf_readf_float(file.get(), data.data(), info.frames) != info.frames)
	{
		LogF(L"Short read of impulse response: %s", filename.c_str());
		return;
	}
	file.reset();
	bool convert = abs(sampleRate - info.samplerate) > 1.f;
	matrix = info.channels == 4 && channelCount >= 2 &&
		(mode == ConvolutionMode::TrueStereo || (mode == ConvolutionMode::Auto && channelCount == 2));
	unsigned count = matrix ? 4 : channelCount;
	vector<vector<float>> ir((min)(count, unsigned(info.channels)));
	for (unsigned c = 0; c < ir.size(); ++c)
	{
		auto& taps = ir[c];
		taps.resize(size_t(info.frames));
		for (size_t i = 0; i < taps.size(); ++i)
			taps[i] = data[i * info.channels + c];
		if (convert)
			taps = resample(taps, ratio);
	}
	if (convert)
		LogF(L"Resampled impulse response from %d Hz to %.0f Hz", info.samplerate, sampleRate);
	if (matrix && layout == TrueStereoLayout::LL_RL_LR_RR)
		swap(ir[1], ir[2]);

	fftwf_make_planner_thread_safe();
	filters.resize(count);
	for (unsigned i = 0; i < count; ++i)
	{
		auto& taps = ir[i % ir.size()];
		hcInitSingle(&filters[i], taps.data(), int(taps.size()), frameCount, 1);
	}
}
