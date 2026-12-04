// reading_buf: a fixed-size ring buffer of sensor readings (floats) with simple statistics.
//
// Pure C: no ESP-IDF or FreeRTOS headers, so it can be unit-tested on the PC (test/host/).
// The module never allocates memory: the caller hands in the storage array once, in reading_buf_init().
// When the buffer is full, a new reading OVERWRITES THE OLDEST one and the "dropped" counter goes up.
//
// Not thread-safe on its own: if several tasks use the same buffer, the caller must lock around each call.

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float *data;       // caller-provided storage, `capacity` floats long
    uint32_t capacity; // maximum number of readings kept
    uint32_t head;     // index where the next reading will be written
    uint32_t count;    // readings currently stored (0..capacity)
    uint32_t dropped;  // readings overwritten since the last clear
} reading_buf_t;

typedef struct {
    uint32_t count;   // readings the statistics are based on (0 = buffer empty)
    float avg;        // average; 0 when count == 0
    float min;        // smallest reading; 0 when count == 0
    float max;        // largest reading; 0 when count == 0
    uint32_t dropped; // readings lost to overwriting since the last clear
} reading_stats_t;

// Prepare `buf` to use `storage` (an array of `capacity` floats, capacity > 0). Starts empty.
void reading_buf_init(reading_buf_t *buf, float *storage, uint32_t capacity);

// Add one reading. If the buffer is full, the oldest reading is replaced and `dropped` grows by 1.
void reading_buf_push(reading_buf_t *buf, float value);

// Compute count/avg/min/max/dropped over the readings currently stored. Does not change the buffer.
void reading_buf_get_stats(const reading_buf_t *buf, reading_stats_t *out);

// Forget all readings and reset the dropped counter. The storage array is reused.
void reading_buf_clear(reading_buf_t *buf);

#ifdef __cplusplus
}
#endif
