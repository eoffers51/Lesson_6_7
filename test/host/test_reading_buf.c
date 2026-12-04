// Host unit tests for components/reading_buf. Built and run on the PC by test/host/run.ps1.
// Uses no test framework: CHECK() prints the failing line and counts it, main() returns non-zero on any failure.

#include <inttypes.h>
#include <math.h>
#include <stdio.h>

#include "reading_buf.h"

static int s_failures = 0;

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                     \
            s_failures++;                                                                                              \
        }                                                                                                              \
    } while (0)

// Floats are not exact (0.1 has no exact binary form), so compare with a small tolerance.
#define CHECK_NEAR(actual, expected) CHECK(fabsf((actual) - (expected)) < 0.001f)

// Small capacity on purpose: easy to fill and overflow by hand.
#define TEST_CAPACITY 4

static float s_storage[TEST_CAPACITY];
static reading_buf_t s_buf;

static void test_empty(void)
{
    reading_stats_t st;
    reading_buf_init(&s_buf, s_storage, TEST_CAPACITY);
    reading_buf_get_stats(&s_buf, &st);
    CHECK(st.count == 0);
    CHECK(st.dropped == 0);
    CHECK_NEAR(st.avg, 0.0f);
    CHECK_NEAR(st.min, 0.0f);
    CHECK_NEAR(st.max, 0.0f);
}

static void test_partial(void)
{
    reading_stats_t st;
    reading_buf_init(&s_buf, s_storage, TEST_CAPACITY);
    reading_buf_push(&s_buf, 1.0f);
    reading_buf_push(&s_buf, 2.0f);
    reading_buf_push(&s_buf, 6.0f);
    reading_buf_get_stats(&s_buf, &st);
    CHECK(st.count == 3);
    CHECK(st.dropped == 0);
    CHECK_NEAR(st.avg, 3.0f);
    CHECK_NEAR(st.min, 1.0f);
    CHECK_NEAR(st.max, 6.0f);
}

// All readings below zero: catches a max that starts at 0 instead of at the first reading.
static void test_negative_values(void)
{
    reading_stats_t st;
    reading_buf_init(&s_buf, s_storage, TEST_CAPACITY);
    reading_buf_push(&s_buf, -5.0f);
    reading_buf_push(&s_buf, -3.0f);
    reading_buf_get_stats(&s_buf, &st);
    CHECK_NEAR(st.min, -5.0f);
    CHECK_NEAR(st.max, -3.0f);
    CHECK_NEAR(st.avg, -4.0f);
}

static void test_exactly_full(void)
{
    reading_stats_t st;
    reading_buf_init(&s_buf, s_storage, TEST_CAPACITY);
    for (int i = 1; i <= TEST_CAPACITY; i++) {
        reading_buf_push(&s_buf, (float)i); // 1, 2, 3, 4
    }
    reading_buf_get_stats(&s_buf, &st);
    CHECK(st.count == TEST_CAPACITY);
    CHECK(st.dropped == 0); // full, but nothing lost yet
    CHECK_NEAR(st.avg, 2.5f);
    CHECK_NEAR(st.min, 1.0f);
    CHECK_NEAR(st.max, 4.0f);
}

static void test_overflow_overwrites_oldest(void)
{
    reading_stats_t st;
    reading_buf_init(&s_buf, s_storage, TEST_CAPACITY);
    for (int i = 1; i <= TEST_CAPACITY + 2; i++) {
        reading_buf_push(&s_buf, (float)i); // 1..6: readings 1 and 2 are the oldest and must be gone
    }
    reading_buf_get_stats(&s_buf, &st);
    CHECK(st.count == TEST_CAPACITY);
    CHECK(st.dropped == 2);
    CHECK_NEAR(st.min, 3.0f); // 1 and 2 overwritten
    CHECK_NEAR(st.max, 6.0f); // the newest reading is kept
    CHECK_NEAR(st.avg, 4.5f); // (3 + 4 + 5 + 6) / 4
}

static void test_clear(void)
{
    reading_stats_t st;
    reading_buf_init(&s_buf, s_storage, TEST_CAPACITY);
    for (int i = 1; i <= TEST_CAPACITY + 2; i++) {
        reading_buf_push(&s_buf, (float)i);
    }
    reading_buf_clear(&s_buf);
    reading_buf_get_stats(&s_buf, &st);
    CHECK(st.count == 0);
    CHECK(st.dropped == 0);

    // After a clear the buffer must work like new, with no leftovers from before.
    reading_buf_push(&s_buf, 10.0f);
    reading_buf_get_stats(&s_buf, &st);
    CHECK(st.count == 1);
    CHECK_NEAR(st.avg, 10.0f);
    CHECK_NEAR(st.min, 10.0f);
    CHECK_NEAR(st.max, 10.0f);
}

int main(void)
{
    test_empty();
    test_partial();
    test_negative_values();
    test_exactly_full();
    test_overflow_overwrites_oldest();
    test_clear();

    if (s_failures != 0) {
        printf("%d check(s) FAILED\n", s_failures);
        return 1;
    }
    printf("All reading_buf tests passed\n");
    return 0;
}
