#pragma once
#include "IFilterFactory.h"
class CompanderFilterFactory : public IFilterFactory
{
  public:
    std::vector<IFilter *> createFilter(const std::wstring &, std::wstring &, std::wstring &) override;
};
