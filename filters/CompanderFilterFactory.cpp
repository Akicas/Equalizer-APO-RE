#include "CompanderFilterFactory.h"
#include "CompanderFilter.h"
#include "FilterEngine.h"
#include "helpers/LogHelper.h"
#include "stdafx.h"
#include <filesystem>
using namespace std;
vector<IFilter *> CompanderFilterFactory::createFilter(const wstring &path, wstring &command, wstring &params)
{
    if (_wcsicmp(command.c_str(), L"Compander"))
        return {};
    CompanderConfig config(params);

    return {new (MemoryHelper::alloc(sizeof(CompanderFilter))) CompanderFilter(std::move(config))};
}
