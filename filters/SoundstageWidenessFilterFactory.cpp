#include "SoundstageWidenessFilterFactory.h"
#include "FilterEngine.h"
#include "SoundstageWidenessFilter.h"
#include "helpers/LogHelper.h"
#include "stdafx.h"
#include <filesystem>
using namespace std;
vector<IFilter *> SoundstageWidenessFilterFactory::createFilter(const wstring &path, wstring &command, wstring &params)
{
    if (_wcsicmp(command.c_str(), L"SoundstageWideness"))
        return {};
    SoundstageWidenessConfig config(params);
    if (engine && engine->isCapture())
    {
        TraceF(L"SoundstageWideness skipped on Capture");
        return {};
    }
    return {new (MemoryHelper::alloc(sizeof(SoundstageWidenessFilter))) SoundstageWidenessFilter(std::move(config))};
}
