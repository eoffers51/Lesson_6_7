// Homework 6.7 - refactored weather station (the original is main-to-refactor.c).
//
// Two simulated sensors (temperature, humidity) each push readings into their own fixed-size buffer.
// Every 2 seconds the report task prints average/min/max per sensor and clears both buffers.
// Every report cycle also prints free heap, minimum free heap and each task's stack high-water mark.
//
// Memory: everything (buffers, task stacks, task control blocks, the mutex) is a static variable.
// Nothing in this file calls malloc/realloc/free.

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "esp_random.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "reading_buf.h"

// ---- Sensor simulation: same value ranges and timing as the original ----
#define TEMP_PERIOD_MS 100    // original: vTaskDelay(10) at 100 Hz tick
#define HUM_PERIOD_MS 50      // original: vTaskDelay(5)
#define HUM_HANG_MS 3000      // original: vTaskDelay(300), the sensor "hangs"
#define HUM_HANG_CHANCE 50    // 1 reading in 50 is followed by a hang
#define REPORT_PERIOD_MS 2000 // one report every 2 s

// ---- Buffer size ----
// Per 2 s report period the temperature task makes ~20 readings and the humidity task ~40.
// A humidity hang (3 s) can leave its buffer empty for one report: that cycle prints "No data yet"
// and keeps both buffers, so temperature holds two periods (~40). A hang is shorter than two periods,
// so this cannot happen twice in a row. 64 is therefore enough for this timing with margin to spare.
// Full-buffer policy (a safeguard if the timing changes or the report task is delayed): overwrite the
// oldest reading and count it as "dropped", so the report always describes the most recent readings.
#define READINGS_CAPACITY 64

// ---- Task settings ----
// On ESP-IDF stack sizes are in BYTES (StackType_t is uint8_t). Sized from uxTaskGetStackHighWaterMark:
// with 2048/2048/4096 the tasks used temp 648, hum 648, report 936 bytes (report does the float printf).
// The sizes below keep more than the used amount again as margin.
#define TEMP_STACK_SIZE 1536
#define HUM_STACK_SIZE 1536
#define REPORT_STACK_SIZE 2048
#define TASK_PRIORITY 5 // same priority as the original tasks

static const char TEMP_NAME[] = "temperature";
static const char HUM_NAME[] = "humidity";

// ---- Shared data: the two buffers, protected by one mutex ----
static float s_temp_storage[READINGS_CAPACITY];
static float s_hum_storage[READINGS_CAPACITY];
static reading_buf_t s_temp_buf;
static reading_buf_t s_hum_buf;

static StaticSemaphore_t s_buf_lock_storage; // the mutex's memory, so no heap is used
static SemaphoreHandle_t s_buf_lock;         // must be held for every access to s_temp_buf / s_hum_buf

// ---- Static task memory: stack + task control block (TCB) per task ----
static StackType_t s_temp_stack[TEMP_STACK_SIZE];
static StackType_t s_hum_stack[HUM_STACK_SIZE];
static StackType_t s_report_stack[REPORT_STACK_SIZE];
static StaticTask_t s_temp_tcb;
static StaticTask_t s_hum_tcb;
static StaticTask_t s_report_tcb;

// Written once in app_main. The report task reads the producers' handles for their stack high-water
// marks. All three are kept in statics (not locals) so they stay used even if asserts are compiled out.
static TaskHandle_t s_temp_task;
static TaskHandle_t s_hum_task;
static TaskHandle_t s_report_task;

// Push one reading while holding the lock. The lock is held only for the push itself.
static void push_reading(reading_buf_t *buf, float value)
{
    xSemaphoreTake(s_buf_lock, portMAX_DELAY); // portMAX_DELAY: wait as long as needed, never time out
    reading_buf_push(buf, value);
    xSemaphoreGive(s_buf_lock);
}

static void temp_task(void *arg)
{
    (void)arg;
    while (1) {
        float value = 20.0f + (float)(esp_random() % 100) / 10.0f; // 20.0 .. 29.9
        push_reading(&s_temp_buf, value);
        vTaskDelay(pdMS_TO_TICKS(TEMP_PERIOD_MS));
    }
}

static void hum_task(void *arg)
{
    (void)arg;
    while (1) {
        float value = 40.0f + (float)(esp_random() % 300) / 10.0f; // 40.0 .. 69.9
        push_reading(&s_hum_buf, value);

        if (esp_random() % HUM_HANG_CHANCE == 0) {
            vTaskDelay(pdMS_TO_TICKS(HUM_HANG_MS)); // the sensor "hangs"
        }
        vTaskDelay(pdMS_TO_TICKS(HUM_PERIOD_MS));
    }
}

static void report_task(void *arg)
{
    (void)arg;
    // vTaskDelayUntil wakes at fixed times (start + 2 s, + 4 s, ...), whatever the work in between took.
    TickType_t last_wake = xTaskGetTickCount();

    while (1) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(REPORT_PERIOD_MS));

        // Take a snapshot of both buffers and, only if both have data, clear them, all under one
        // lock so no reading can arrive between "computed" and "cleared" and be lost unseen.
        reading_stats_t t;
        reading_stats_t h;
        xSemaphoreTake(s_buf_lock, portMAX_DELAY);
        reading_buf_get_stats(&s_temp_buf, &t);
        reading_buf_get_stats(&s_hum_buf, &h);
        bool have_data = (t.count > 0 && h.count > 0);
        if (have_data) {
            reading_buf_clear(&s_temp_buf);
            reading_buf_clear(&s_hum_buf);
        }
        xSemaphoreGive(s_buf_lock);

        uint32_t heap_free = esp_get_free_heap_size();
        uint32_t heap_min = esp_get_minimum_free_heap_size();

        // Printing is slow (UART), so it happens after the lock is released: producers never wait on it.
        if (have_data) {
            printf("%s: avg=%.1f min=%.1f max=%.1f n=%" PRIu32 " | %s: avg=%.1f min=%.1f max=%.1f n=%" PRIu32,
                   TEMP_NAME, t.avg, t.min, t.max, t.count, HUM_NAME, h.avg, h.min, h.max, h.count);
        } else {
            printf("No data yet");
        }
        // Heap numbers close the report line in both cases. min = lowest free heap since boot.
        printf(" | free heap: %" PRIu32 " | min free heap: %" PRIu32 "\n", heap_free, heap_min);

        // Diagnostics, every cycle. High-water mark = the least free stack seen so far, in bytes.
        printf("  stack free (bytes): temp=%" PRIu32 " hum=%" PRIu32 " report=%" PRIu32 " | dropped: temp=%" PRIu32
               " hum=%" PRIu32 "\n",
               (uint32_t)uxTaskGetStackHighWaterMark(s_temp_task), (uint32_t)uxTaskGetStackHighWaterMark(s_hum_task),
               (uint32_t)uxTaskGetStackHighWaterMark(NULL), t.dropped, h.dropped);
    }
}

void app_main(void)
{
    // 1. Buffers and mutex first: the tasks use them as soon as they start.
    reading_buf_init(&s_temp_buf, s_temp_storage, sizeof(s_temp_storage) / sizeof(s_temp_storage[0]));
    reading_buf_init(&s_hum_buf, s_hum_storage, sizeof(s_hum_storage) / sizeof(s_hum_storage[0]));
    s_buf_lock = xSemaphoreCreateMutexStatic(&s_buf_lock_storage);
    configASSERT(s_buf_lock != NULL);

    // 2. Tasks, with stacks and TCBs from the static arrays above (no heap).
    s_temp_task = xTaskCreateStatic(temp_task, "temp", TEMP_STACK_SIZE, NULL, TASK_PRIORITY, s_temp_stack, &s_temp_tcb);
    configASSERT(s_temp_task != NULL);
    s_hum_task = xTaskCreateStatic(hum_task, "hum", HUM_STACK_SIZE, NULL, TASK_PRIORITY, s_hum_stack, &s_hum_tcb);
    configASSERT(s_hum_task != NULL);
    // Created last: by the time it first reads s_temp_task / s_hum_task (after 2 s), both are set.
    s_report_task =
        xTaskCreateStatic(report_task, "report", REPORT_STACK_SIZE, NULL, TASK_PRIORITY, s_report_stack, &s_report_tcb);
    configASSERT(s_report_task != NULL);
}
