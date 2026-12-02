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

static int16_t axis(const uint8_t *p)
{
    return (int16_t)((uint16_t)p[0] << 8 | p[1]);
}

bool capture_reading(capture_t *c, uint32_t pending, int64_t us, const uint8_t *axes)
{
    if (!pending || !axes) {
        capture_reset(c);
        return false;
    }
    if (c->filled) {
        unsigned last = (c->next + WINDOW - 1) % WINDOW;
        if (pending > 1 || us - c->ring[last].us > 15000) capture_reset(c);
    }
    sample_t sample = {us, axis(axes), axis(axes + 2), axis(axes + 4)};
    return capture_push(c, sample);
}
