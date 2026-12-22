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
#include <filesystem>

#include "helpers/LogHelper.h"
#include "helpers/StringHelper.h"
#include "FilterEngine.h"
#include "IncludeFilterFactory.h"

using namespace std;

const int RECURSION_LIMIT = 100;

void IncludeFilterFactory::initialize(FilterEngine* engine)
{
	this->engine = engine;
}

vector<IFilter*> IncludeFilterFactory::startOfConfiguration()
{
	recursionDepth = -1;

	return vector<IFilter*>();
}

vector<IFilter*> IncludeFilterFactory::startOfFile(const wstring& configPath)
{
	recursionDepth++;

	return vector<IFilter*>();
}

vector<IFilter*> IncludeFilterFactory::createFilter(const wstring& configPath, wstring& command, wstring& parameters)
{
	if (command == L"Include")
	{
		const auto value = StringHelper::trim(parameters);
		if (value.empty())
		{
			command = L"";
			return {};
		}

		const auto includePath = std::filesystem::absolute(
			std::filesystem::path(configPath).parent_path() / value).lexically_normal().wstring();

		if (recursionDepth >= RECURSION_LIMIT)
			LogF(L"Skipping include of %s as recursion limit of %d has been reached", value.c_str(), RECURSION_LIMIT);
		else
			engine->loadConfigFile(includePath);
		command = L"";
	}

	return vector<IFilter*>();
}

std::vector<IFilter*> IncludeFilterFactory::endOfFile(const wstring& configPath)
{
	recursionDepth--;

	return vector<IFilter*>();
}
