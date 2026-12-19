#include "../third_party/jamesdsp/jdsp/jdsp_header.h"
#include <stdlib.h>
extern void NSEEL_HOSTSTUB_EnterMutex(void);
extern void NSEEL_HOSTSTUB_LeaveMutex(void);
void jdsp_lock(JamesDSPLib *p)
{
    NSEEL_HOSTSTUB_EnterMutex();
}
void jdsp_unlock(JamesDSPLib *p)
{
    NSEEL_HOSTSTUB_LeaveMutex();
}
void *jamesCreate(float rate, unsigned frames, float *data)
{
    JamesDSPLib *p = calloc(1, sizeof(*p));
    if (p)
    {
        p->fs = rate;
        p->blockSizeMax = p->blockSize = frames;
        for (size_t i = 0; i < 6; i++)
            p->tmpBuffer[i] = data + i * frames;
    }
    return p;
}
