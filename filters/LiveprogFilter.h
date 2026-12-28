#pragma once
#include "JamesFilter.h"
#include <atomic>
#include "LiveprogConfig.h"
#pragma AVRT_VTABLES_BEGIN
class LiveprogFilter : public JamesFilter
{
    std::atomic<bool> faulted{false};
    std::wstring faultMessage;
    LiveprogConfig config;
    void setup(void *) override;

  public:
    explicit LiveprogFilter(LiveprogConfig c) : JamesFilter(LiveProgProcess, LiveProgDestructor), config(std::move(c))
    {
    }
    ~LiveprogFilter() override;
    bool getInPlace() override { return false; }
    void process(float **out, float **in, unsigned frames) override;
    std::string error;
};
#pragma AVRT_VTABLES_END
