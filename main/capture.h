#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { PRE = 200, POST = 200, WINDOW = PRE + 1 + POST };
typedef struct {
    int64_t us;
    int16_t x, y, z;
} sample_t;

typedef struct {
    sample_t ring[WINDOW];
    unsigned next, filled, after;
    bool triggered;
} capture_t;

void capture_reset(capture_t *c);
bool capture_push(capture_t *c, sample_t sample);
sample_t capture_at(const capture_t *c, unsigned index);

// A missing reading or a discontinuity discards any unfinished event.
bool capture_reading(capture_t *c, uint32_t pending, int64_t us, const uint8_t *axes);
