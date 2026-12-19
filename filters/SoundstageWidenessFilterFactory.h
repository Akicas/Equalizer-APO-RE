#pragma once
#include "IFilterFactory.h"
class SoundstageWidenessFilterFactory : public IFilterFactory
{
    FilterEngine *engine = nullptr;

  public:
    void initialize(FilterEngine *e) override
    {
        engine = e;
    }
    std::vector<IFilter *> createFilter(const std::wstring &, std::wstring &, std::wstring &) override;
};
