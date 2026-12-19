#include "LiveprogFilterFactory.h"
#include "FilterEngine.h"
#include "LiveprogFilter.h"
#include "helpers/LogHelper.h"
#include "stdafx.h"
#include <filesystem>
using namespace std;
vector<IFilter *> LiveprogFilterFactory::createFilter(const wstring &path, wstring &command, wstring &params)
{
    if (_wcsicmp(command.c_str(), L"Liveprog"))
        return {};
    LiveprogConfig config(params);
    if (!config.file.empty())
    {
        config.file =
            filesystem::absolute(filesystem::path(path).parent_path() / config.file).lexically_normal().wstring();
        if (engine)
            engine->watchFile(config.file);
    }
    return {new (MemoryHelper::alloc(sizeof(LiveprogFilter))) LiveprogFilter(std::move(config))};
}
