#pragma once
#include "JamesConfig.h"
#include <vector>
struct LiveprogConfig
{
    std::wstring file, params;
    struct Parameter
    {
        std::wstring name, label, options;
        double low, high, step, initial, current;
    };
    std::wstring description;
    std::vector<Parameter> parameters;
    explicit LiveprogConfig(const std::wstring &s) : file(james::value(s, L"File")), params(james::value(s, L"Params"))
    {
        if (file.empty() && s.find(L'=') == s.npos)
            file = james::trim(s);
    }
    std::string read();
};
