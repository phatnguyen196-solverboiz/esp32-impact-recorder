#include <assert.h>
#include <stdio.h>
#include "capture.h"

static capture_t c;
static sample_t sample(int n, int16_t x)
{
    return (sample_t){.us = n * 10000LL, .x = x, .z = 4096};
}
int main(void)
{
    capture_push(&c, sample(0, 16000));
    assert(!c.triggered);
    for (int i = 1; i <= 750; i++) assert(!capture_push(&c, sample(i, 0)));
    assert(!capture_push(&c, sample(751, -30000)));
    assert(c.triggered);
    for (int i = 1; i <= POST; i++)
        assert(capture_push(&c, sample(751+i, 0)) == (i == POST));
    for (int i = 0; i < WINDOW; i++)
        assert(capture_at(&c, i).us == (751-PRE+i) * 10000LL);
    capture_reset(&c);
    assert(!c.triggered && c.filled == 0);
    puts("PASS: warm-up, trigger, wraparound, ordered 401-sample window, re-arm");
}
