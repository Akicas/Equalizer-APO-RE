#include "CompanderFilter.h"
#include "helpers/LogHelper.h"
#include "stdafx.h"
void CompanderFilter::setup(void *p)
{
    CompressorConstructor(p);
    CompressorSetParam(p, float(config.time), config.granularity, config.resolution, 1);
    CompressorSetGain(p, config.freq, config.gain, 1);
}

unsigned CompanderFilter::getAlgorithmicLatency() const
{
    auto state = firstActiveState();
    return state ? CompressorGetLatency(state) : 0;
}

unsigned CompanderFilter::getWarmupFrames() const
{
    auto state = firstActiveState();
    return state ? CompressorGetWarmupFrames(state) : 0;
}
