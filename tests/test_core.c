#include <assert.h>
#include <stdio.h>
#include "capture.h"

static capture_t c;

static void warm_up(unsigned count)
{
    for (unsigned i = 0; i < count; i++)
        assert(!capture_push(&c, (sample_t){.us = 10000LL * (i + 1), .z = 4096}));
}

static void test_trigger_boundary(void)
{
    const struct { int16_t x, y, z; bool fires; } cases[] = {
        {8191, 0, 0, false}, {8192, 0, 0, true}, {0, -8192, 0, true},
        {0, 0, 8192, true}, {5792, 5792, 0, false}, {5793, 5793, 0, true},
        {INT16_MIN, INT16_MAX, INT16_MIN, true}, {0, 0, 4096, false}
    };
    for (unsigned i = 0; i < sizeof(cases)/sizeof(cases[0]); i++) {
        capture_reset(&c);
        warm_up(PRE - 1);
        assert(!capture_push(&c, (sample_t){.x = INT16_MAX}));
        assert(!c.triggered);
        assert(!capture_push(&c, (sample_t){.x=cases[i].x, .y=cases[i].y, .z=cases[i].z}));
        assert(c.triggered == cases[i].fires);
    }
}

// Use the unbounded sample number as the reference, independent of ring indexing.
static sample_t trace(int n, int trigger)
{
    return (sample_t){
        .us = 5000000000LL + n * 10000LL + n % 23,
        .x = (n == trigger || n == trigger + 19) ? -26000 : n % 1000,
        .y = -(n % 4096), .z = 4096
    };
}

static void test_all_ring_positions(void)
{
    assert(PRE == 200 && POST == 200 && WINDOW == 401);
    for (int phase = 0; phase < WINDOW; phase++) {
        capture_reset(&c);
        int trigger = 2 * WINDOW + phase;
        for (int n = 0; n <= trigger + POST; n++)
            assert(capture_push(&c, trace(n, trigger)) == (n == trigger + POST));
        for (int n = 0; n < WINDOW; n++) {
            sample_t want = trace(trigger - PRE + n, trigger);
            sample_t got = capture_at(&c, n);
            assert(got.us == want.us && got.x == want.x && got.y == want.y && got.z == want.z);
        }
    }
}

static void test_interrupted_acquisition(void)
{
    const uint8_t rest[] = {0, 0, 0, 0, 0x10, 0};
    const uint8_t hit[] = {0x80, 0, 0x7f, 0xff, 0xff, 0xfe};
    for (int fault = 0; fault < 4; fault++) {
        capture_reset(&c);
        warm_up(PRE);
        int64_t us = PRE * 10000LL + 15000; // Exactly 15 ms is continuous.
        assert(!capture_reading(&c, 1, us, hit) && c.triggered);
        // Interrupt late in the post-trigger window, one sample before completion.
        for (int i = 1; i < POST; i++)
            assert(!capture_reading(&c, 1, us += 10000, rest));
        us += fault == 3 ? 15001 : 10000;
        unsigned pending = fault == 0 ? 0 : (fault == 2 ? 2 : 1);
        assert(!capture_reading(&c, pending, us, fault == 1 ? NULL : rest));
        assert(!c.triggered && c.filled == (fault >= 2 ? 1u : 0u));
        int64_t resumed = us + 10000;
        for (int i = 0; i < PRE; i++)
            assert(!capture_reading(&c, 1, us += 10000, rest));
        assert(!capture_reading(&c, 1, us += 10000, hit));
        for (int i = 1; i <= POST; i++)
            assert(capture_reading(&c, 1, us += 10000, rest) == (i == POST));
        assert(capture_at(&c, 0).us == resumed);
        sample_t trigger = capture_at(&c, PRE);
        assert(trigger.x == INT16_MIN && trigger.y == INT16_MAX && trigger.z == -2);
    }
}

int main(void)
{
    test_trigger_boundary();
    test_all_ring_positions();
    test_interrupted_acquisition();
    puts("PASS: trigger boundaries, every ring position, interrupted capture and recovery");
}
