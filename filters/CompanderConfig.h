#pragma once
#include "JamesConfig.h"
struct CompanderConfig
{
    double time;
    int granularity, resolution;
    double freq[7] = {95, 200, 400, 800, 1600, 3400, 7500}, gain[7] = {};
    std::wstring serialize() const
    {
        std::wostringstream out;
        out.imbue(std::locale::classic());
        out.precision(15);
        out << L"TimeConstant=" << time << L" Granularity=" << granularity << L" TFResolution=" << resolution
            << L" Points=\"";
        for (int i = 0; i < 7; i++)
            out << (i ? L"; " : L"") << freq[i] << L":" << gain[i];
        return out.str() + L"\"";
    }
    explicit CompanderConfig(const std::wstring &s)
    {
        using namespace james;
        time = number(value(s, L"TimeConstant"), .22, .001, 10);
        granularity = int(number(value(s, L"Granularity"), 2, 0, 4));
        resolution = int(number(value(s, L"TFResolution"), 0, 0, 3));
        std::wistringstream points(value(s, L"Points"));
        std::pair<double, double> bands[7];
        for (auto &b : bands)
        {
            std::wstring token;
            if (!std::getline(points, token, L';'))
                return;
            auto sep = token.find(L':');
            if (sep == token.npos)
                return;
            b = {number(token.substr(0, sep), 0, 20, 20000), number(token.substr(sep + 1), 0, -1.2, 1.2)};
            if (!b.first)
                return;
        }
        std::sort(bands, bands + 7);
        for (int i = 0; i < 7; i++)
        {
            freq[i] = std::clamp(bands[i].first, i ? freq[i - 1] + 1 : 20., 19994. + i);
            gain[i] = bands[i].second;
        }
    }
};
