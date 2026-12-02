#include "capture.h"

void capture_reset(capture_t *c)
{
    c->next = c->filled = c->after = 0;
    c->triggered = false;
}

bool capture_push(capture_t *c, sample_t s)
{
    unsigned history = c->filled;
    c->ring[c->next] = s;
    c->next = (c->next + 1) % WINDOW;
    if (c->filled < WINDOW) c->filled++;
    if (c->triggered) return ++c->after == POST;

    // MPU6050 at +/-8 g gives 4096 counts/g. Include gravity in magnitude.
    int64_t magnitude2 = (int64_t)s.x*s.x + (int64_t)s.y*s.y + (int64_t)s.z*s.z;
    if (history >= PRE && magnitude2 >= 8192LL * 8192) c->triggered = true;
    return false;
}

sample_t capture_at(const capture_t *c, unsigned index)
{
    return c->ring[(c->next + index) % WINDOW];
}
