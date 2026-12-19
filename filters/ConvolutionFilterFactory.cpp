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
#include <filesystem>
#include "FilterEngine.h"

#include "helpers/MemoryHelper.h"
#include "helpers/StringHelper.h"
#include "helpers/LogHelper.h"
#include "ConvolutionFilter.h"
#include "ConvolutionFilterFactory.h"

using namespace std;

vector<IFilter*> ConvolutionFilterFactory::createFilter(const wstring& configPath, wstring& command, wstring& parameters)
{
	ConvolutionFilter* filter = NULL;

	if (command == L"Convolution")
	{
		auto config = ConvolutionConfig::parse(parameters);
		if (config.path.empty()) return {};
		auto path = filesystem::path(configPath).parent_path() / config.path;
		auto absolutePath = filesystem::absolute(path).lexically_normal().wstring();
		if (engine)
			engine->watchFile(absolutePath);

		void* mem = MemoryHelper::alloc(sizeof(ConvolutionFilter));
		filter = new(mem) ConvolutionFilter(absolutePath, config.mode, config.layout);
	}

	if (filter == NULL)
		return vector<IFilter*>(0);
	return vector<IFilter*>(1, filter);
}
