#pragma once
#include "CompanderConfig.h"
#include "JamesFilter.h"
#pragma AVRT_VTABLES_BEGIN
class CompanderFilter : public JamesFilter
{
    CompanderConfig config;
    void setup(void *) override;

  public:
    unsigned getWarmupFrames() const override;
    unsigned getAlgorithmicLatency() const override;
    explicit CompanderFilter(CompanderConfig c)
        : JamesFilter(CompressorProcess, CompressorDestructor), config(std::move(c))
    {
    }
};
#pragma AVRT_VTABLES_END
