#include "LiveprogFilter.h"
#include "helpers/LogHelper.h"
#include "helpers/StringHelper.h"
#include "stdafx.h"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <regex>
void LiveprogFilter::setup(void *p)
{
    faultMessage = L"Liveprog execution budget exceeded, bypassing until reload: " + config.file;
    LiveProgConstructor(p);
    auto code = config.read();
    int status = LiveProgStringParser(p, code.data());
    error = status <= 0 ? checkErrorCode(status) : "";
    if (status <= 0)
        LogF(L"Liveprog %s: %hs", config.file.c_str(), error.c_str());
}

LiveprogFilter::~LiveprogFilter()
{
    LogHelper::flushAsync();
}

#pragma AVRT_CODE_BEGIN
void LiveprogFilter::process(float **out, float **in, unsigned frames)
{
    auto dry = [&](const auto &p) {
        memmove(out[p.left], in[p.left], frames * sizeof(float));
        if (p.left != p.right)
            memmove(out[p.right], in[p.right], frames * sizeof(float));
    };
    if (!faulted.load(std::memory_order_relaxed))
    {
        int32_t budget = (std::max)(32768, (int32_t)(std::min<uint64_t>(uint64_t(frames) * 1024ULL, INT32_MAX / 2)));
        for (auto &pair : pairs)
        {
            auto &p = *pair;
            if (!p.state)
            {
                dry(p);
                continue;
            }
            for (unsigned offset = 0; offset < frames;)
            {
                unsigned n = (std::min)(frames - offset, limit);
                size_t bytes = n * sizeof(float);
                float *l = p.data.data(), *r = l + limit;
                memcpy(l, in[p.left] + offset, bytes);
                memcpy(r, in[p.right] + offset, bytes);
                if (LiveProgProcessBudget(p.state, n, &budget))
                {
                    faulted.store(true, std::memory_order_release);
                    LogHelper::logAsync(__FILE__, __LINE__, this, faultMessage.c_str());
                    for (auto &original : pairs)
                        dry(*original);
                    return;
                }
                memcpy(out[p.left] + offset, l, bytes);
                if (p.left != p.right)
                    memcpy(out[p.right] + offset, r, bytes);
                offset += n;
            }
        }
        return;
    }
    for (auto &pair : pairs)
        dry(*pair);
}
#pragma AVRT_CODE_END

std::string LiveprogConfig::read()
{
    using namespace std;
    parameters.clear();
    description.clear();
    ifstream input(filesystem::path(file), ios::binary);
    string line, body;
    bool hasInit = false;
    bool hasSample = false;
    ostringstream assignments;
    assignments.imbue(locale::classic());
    assignments << setprecision(16);
    static const wregex declaration(LR"(^([a-zA-Z_]\w*)\s*:\s*([^<]+)<([^,]+),([^,]+),([^>]+)>\s*(\{[^}]*\})?(.*)$)");
    while (getline(input, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (body.empty() && line.compare(0, 3, "\xef\xbb\xbf") == 0)
            line.erase(0, 3);
        auto marker = line.substr(0, line.find("//"));
        auto first = marker.find_first_not_of(" \t");
        if (first != string::npos)
            marker = marker.substr(first, marker.find_last_not_of(" \t") - first + 1);
        if (marker == "@init")
        {
            hasInit = true;
            body += "@init\n0;\n" + assignments.str();
            continue;
        }
        if (marker == "@sample")
        {
            hasSample = true;
            body += "@sample\n";
            continue;
        }
        if (body.empty())
        {
            auto w = james::trim(StringHelper::toWString(line, CP_UTF8));
            wsmatch m;
            if (w.substr(0, 5) == L"desc:")
                description = james::trim(w.substr(5));
            else if (w.size() <= 1024 && regex_match(w, m, declaration))
            {
                using james::number;
                double lo = number(m[3], 0, -1e12, 1e12), hi = number(m[4], lo, lo, 1e12);
                double def = number(m[2], lo, lo, hi);
                double v = number(james::value(params, m[1]), def, lo, hi);
                parameters.push_back(
                    {m[1], james::trim(m[7]), m[6], lo, hi, number(m[5], .01, 1e-9, 1e12), def, v});
                wstring name = m[1];
                assignments << StringHelper::toString(name, CP_UTF8) << "=" << v << ";\n";
            }
            continue;
        }
        body += line + "\n";
    }
    // EEL requires executable init code even for a stateless script.
    if (hasSample && !hasInit)
        body = "@init\n0;\n" + assignments.str() + body;
    return body;
}
