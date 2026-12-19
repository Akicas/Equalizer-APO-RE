#pragma once
#include "JamesFilter.h"
#include "SoundstageWidenessConfig.h"
#pragma AVRT_VTABLES_BEGIN
class SoundstageWidenessFilter : public JamesFilter
{
    SoundstageWidenessConfig config;
    bool stereoPairsOnly() const override { return true; }
    void setup(void *) override;

  public:
    explicit SoundstageWidenessFilter(SoundstageWidenessConfig c)
        : JamesFilter(StereoEnhancementProcess, StereoEnhancementDestructor), config(std::move(c))
    {
    }
    bool supportsCapture() const override
    {
        return false;
    }
};
#pragma AVRT_VTABLES_END
