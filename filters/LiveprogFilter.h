#pragma once
#include "JamesFilter.h"
#include "LiveprogConfig.h"
#pragma AVRT_VTABLES_BEGIN
class LiveprogFilter : public JamesFilter
{
    LiveprogConfig config;
    void setup(void *) override;

  public:
    explicit LiveprogFilter(LiveprogConfig c) : JamesFilter(LiveProgProcess, LiveProgDestructor), config(std::move(c))
    {
    }
    std::string error;
};
#pragma AVRT_VTABLES_END
