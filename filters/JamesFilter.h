#pragma once
#include "IFilter.h"
#include <memory>
#include <cstdint>
extern "C"
{
    void *jamesCreate(float, unsigned, float *);
    void CompressorConstructor(void *);
    void CompressorSetParam(void *, float, int, int, char);
    void CompressorSetGain(void *, double *, double *, char);
    void LiveProgConstructor(void *);
    int LiveProgStringParser(void *, char *);
    const char *checkErrorCode(int);
    void StereoEnhancementConstructor(void *);
    void StereoEnhancementSetParam(void *, float);
    void CompressorDestructor(void *);
    unsigned CompressorGetLatency(void *);
    unsigned CompressorGetWarmupFrames(void *);
    void CompressorProcess(void *, size_t);
    void LiveProgDestructor(void *);
    int LiveProgProcessBudget(void *, size_t, int32_t *);
    void LiveProgProcess(void *, size_t);
    void StereoEnhancementDestructor(void *);
    void StereoEnhancementProcess(void *, size_t);
}
#pragma AVRT_VTABLES_BEGIN
class JamesFilter : public IFilter
{
    using Run = void (*)(void *, size_t);
    using Destroy = void (*)(void *);
    struct Pair
    {
        size_t left, right;
        std::vector<float> data;
        void *state = nullptr;
        Destroy destroy = nullptr;
        ~Pair();
    };
  protected:
    std::vector<std::unique_ptr<Pair>> pairs;
    unsigned limit = 1;
  private:
    Run run;
    Destroy destroy;
    virtual bool stereoPairsOnly() const { return false; }
    virtual void setup(void *) = 0;

  protected:
    void *firstActiveState() const
    {
        for (const auto &pair : pairs)
            if (pair->state)
                return pair->state;
        return nullptr;
    }
    JamesFilter(Run r, Destroy d) : run(r), destroy(d)
    {
    }

  public:
    std::vector<std::wstring> initialize(float, unsigned, std::vector<std::wstring>) override;
    void process(float **, float **, unsigned) override;
};
#pragma AVRT_VTABLES_END
