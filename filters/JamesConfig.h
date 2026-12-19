#pragma once
#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>
namespace james
{
inline std::wstring trim(const std::wstring &s)
{
    auto i = s.find_first_not_of(L" \t\r\n\"");
    return i == s.npos ? L"" : s.substr(i, s.find_last_not_of(L" \t\r\n\"") - i + 1);
}
inline std::wstring value(const std::wstring &s, const std::wstring &key)
{
    size_t i = 0;
    while ((i = s.find_first_not_of(L" ;\t", i)) != s.npos)
    {
        auto eq = s.find(L'=', i);
        if (eq == s.npos)
            break;
        auto start = s.find_first_not_of(L" \t", eq + 1);
        if (start == s.npos)
            break;
        bool quoted = s[start] == L'"';
        start += quoted;
        auto end = s.find_first_of(quoted ? L"\"" : L" ;\t", start);
        if (!quoted && !_wcsicmp(trim(s.substr(i, eq - i)).c_str(), L"File"))
        {
            while (end != s.npos && s[end] != L';')
            {
                auto next = s.find_first_not_of(L" \t", end);
                if (next == s.npos || !_wcsnicmp(s.c_str() + next, L"Params=", 7))
                    break;
                end = s.find_first_of(L" ;\t", next);
            }
        }
        if (!_wcsicmp(trim(s.substr(i, eq - i)).c_str(), key.c_str()))
            return s.substr(start, end - start);
        if (end == s.npos)
            break;
        i = end + 1;
    }
    return {};
}
inline double number(const std::wstring &s, double fallback, double lo, double hi)
{
    std::wistringstream input(s);
    input.imbue(std::locale::classic());
    double v;
    return input >> v && std::isfinite(v) ? std::clamp(v, lo, hi) : fallback;
}
} // namespace james
