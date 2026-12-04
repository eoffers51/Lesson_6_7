// reading_buf: fixed-size ring buffer of readings. See include/reading_buf.h for the contract.

#include <assert.h>
#include <stddef.h>

#include "reading_buf.h"

void reading_buf_init(reading_buf_t *buf, float *storage, uint32_t capacity)
{
    // A bad argument here is a programming error, not a runtime condition: stop loudly.
    assert(buf != NULL && storage != NULL && capacity > 0);
    buf->data = storage;
    buf->capacity = capacity;
    reading_buf_clear(buf);
}

void reading_buf_push(reading_buf_t *buf, float value)
{
    // When full, `head` already points at the oldest reading, so writing there replaces it.
    if (buf->count == buf->capacity) {
        buf->dropped++;
    } else {
        buf->count++;
    }
    buf->data[buf->head] = value;

    // Wrap around to slot 0 after the last slot: this is what makes it a "ring".
    buf->head++;
    if (buf->head == buf->capacity) {
        buf->head = 0;
    }
}

void reading_buf_get_stats(const reading_buf_t *buf, reading_stats_t *out)
{
    out->count = buf->count;
    out->dropped = buf->dropped;
    out->avg = 0.0f;
    out->min = 0.0f;
    out->max = 0.0f;
    if (buf->count == 0) {
        return; // avoid dividing by zero; the caller sees count == 0
    }

    // Avg/min/max do not depend on order, and the stored readings always fill slots 0..count-1
    // (empty after clear, filled from slot 0, and all slots once full), so a plain loop is enough.
    float sum = 0.0f;
    out->min = buf->data[0]; // start from a real reading, not a guess like 1000 / -1000
    out->max = buf->data[0];
    for (uint32_t i = 0; i < buf->count; i++) {
        float v = buf->data[i];
        sum += v;
        if (v < out->min) {
            out->min = v;
        }
        if (v > out->max) {
            out->max = v;
        }
    }
    out->avg = sum / (float)buf->count;
}

void reading_buf_clear(reading_buf_t *buf)
{
    // Old values stay in the array but are ignored: only `count` says what is valid.
    buf->head = 0;
    buf->count = 0;
    buf->dropped = 0;
}
