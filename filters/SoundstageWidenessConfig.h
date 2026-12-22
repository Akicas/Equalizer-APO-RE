#pragma once
#include "JamesConfig.h"
struct SoundstageWidenessConfig
{
    int level;
    explicit SoundstageWidenessConfig(const std::wstring &s)
        : level(int(james::number(james::value(s, L"Level"), 50, 30, 75)))
    {
    }
};
