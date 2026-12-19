#include "JamesFilter.h"
#include "helpers/LogHelper.h"
#include "stdafx.h"
#include <mutex>
// Setup enters the vendor lock recursively. Processing uses only pair-local state.
static std::recursive_mutex setupMutex;
extern "C" void NSEEL_HOSTSTUB_EnterMutex()
{
    setupMutex.lock();
}
extern "C" void NSEEL_HOSTSTUB_LeaveMutex()
{
    setupMutex.unlock();
}
JamesFilter::Pair::~Pair()
{
    std::lock_guard guard(setupMutex);
    if (state)
    {
        destroy(state);
        free(state);
    }
}
std::vector<std::wstring> JamesFilter::initialize(float rate, unsigned frames, std::vector<std::wstring> names)
{
    std::lock_guard guard(setupMutex);
    pairs.clear();
    limit = frames ? frames : 1;
    const auto channels = names.size();
    std::vector<bool> used(channels);
    auto add = [&](size_t left, size_t right, bool active) {
        auto pair = std::make_unique<Pair>();
        pair->left = left;
        pair->right = right;
        used[left] = used[right] = true;
        if (active)
        {
            pair->data.resize(size_t(limit) * 6);
            pair->destroy = destroy;
            pair->state = jamesCreate(rate, limit, pair->data.data());
            if (pair->state)
                setup(pair->state);
        }
        pairs.push_back(std::move(pair));
    };
    if (stereoPairsOnly())
    {
        if (channels == 2 && ((names[0].empty() && names[1].empty()) ||
                              (names[0] == L"1" && names[1] == L"2")))
            add(0, 1, true);
        for (auto prefix : {L"", L"R", L"S"})
        {
            auto findChannel = [&](const std::wstring &name) {
                for (size_t i = 0; i < channels; ++i)
                    if (!used[i] && !_wcsicmp(names[i].c_str(), name.c_str()))
                        return i;
                return channels;
            };
            auto left = findChannel(std::wstring(prefix) + L"L");
            auto right = findChannel(std::wstring(prefix) + L"R");
            if (left < channels && right < channels)
                add(left, right, true);
        }
        for (size_t i = 0; i < channels; ++i)
            if (!used[i])
                add(i, i, false);
    }
    else
        for (size_t i = 0; i < channels; i += 2)
            add(i, i + 1 < channels ? i + 1 : i, true);
    return names;
}
#pragma AVRT_CODE_BEGIN
void JamesFilter::process(float **out, float **in, unsigned frames)
{
    for (auto &pair : pairs)
    {
        auto &p = *pair;
        for (unsigned offset = 0; offset < frames;)
        {
            unsigned n = (std::min)(frames - offset, limit);
            size_t bytes = n * sizeof(float);
            if (p.state)
            {
                float *l = p.data.data(), *r = l + limit;
                memcpy(l, in[p.left] + offset, bytes);
                memcpy(r, in[p.right] + offset, bytes);
                run(p.state, n);
                memcpy(out[p.left] + offset, l, bytes);
                if (p.left != p.right)
                    memcpy(out[p.right] + offset, r, bytes);
            }
            else
            {
                memmove(out[p.left] + offset, in[p.left] + offset, bytes);
                if (p.left != p.right)
                    memmove(out[p.right] + offset, in[p.right] + offset, bytes);
            }
            offset += n;
        }
    }
}

#pragma AVRT_CODE_END
