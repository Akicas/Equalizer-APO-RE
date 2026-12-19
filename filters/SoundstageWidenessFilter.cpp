#include "SoundstageWidenessFilter.h"
#include "helpers/LogHelper.h"
#include "stdafx.h"
void SoundstageWidenessFilter::setup(void *p)
{
    StereoEnhancementConstructor(p);
    StereoEnhancementSetParam(p, config.level / 100.f);
}
