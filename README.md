# Lesson 6.7: Heap, Dynamic Memory and Refactoring

Beetroot Academy homework 6.7 for an ESP32-S3 DevKitC-1 (ESP-IDF v6.1.1). A "weather station": two simulated sensors collect readings and a report task prints average, minimum and maximum every 2 seconds. The job was to refactor [the original](main/main-to-refactor.c) into [code](main/main.c) that can run for weeks. The full requirements are in [TASK.md](TASK.md).

No external wiring: the sensors are `esp_random()` and the output is the serial log (115200 baud).

## Result

| | Before | After |
|---|---|---|
| Free heap, first report → last (180 s) | 380560 → 376008 (falling) | 398000 → 398000 |
| Minimum free heap, first → last | 376600 → 375712 | 393796 → 393796 |
| Heap use after startup | `realloc` per reading, `malloc`/`free` per report | none |

Full serial logs: [before](docs/logs/before.txt), [after](docs/logs/after.txt). Both were captured on the board with the same build configuration.

## Problems found and how they were fixed

"After a week" is reasoned from the code and extrapolated from the 180 s log. Nothing was run for a week.

### Memory

| # | What is wrong | What it leads to after a week without reboot | Fix |
|---|---|---|---|
| 1 | `report = malloc(256)` is skipped past `free(report)` by the `continue` in the "No data yet" path | A leak of about 260 bytes each time. The log loses about 4.5 KB in 180 s, so the roughly 376 KB left would be gone in about 4 hours, long before a week | No report buffer at all: `printf` prints directly |
| 2 | `realloc` grows each buffer by one float for every reading | About 30 reallocations per second, around 18 million a week: heap fragmentation and unpredictable timing, until a larger block no longer fits | Two static arrays of 64 floats used as ring buffers ([reading_buf](components/reading_buf/reading_buf.c)) |
| 3 | No `NULL` check after `malloc` / `realloc`; `data = realloc(data, ...)` also loses the old pointer on failure | Once the heap is exhausted (see 1), a write through `NULL` panics and the board reboots | No allocation, so nothing can fail |
| 4 | While one sensor has no data, nothing is cleared, and the other buffer has no limit | A stuck sensor grows the other buffer until the heap is full | Fixed capacity with a stated full-buffer policy (below) |
| 5 | Sensor structs and constant names are allocated on the heap and copied with `strcpy` | No growth, but wasted heap, unchecked allocations and a possible overflow of the 16-byte name | Static objects and `const char[]` names |

### Concurrency

| # | What is wrong | What it leads to after a week without reboot | Fix |
|---|---|---|---|
| 6 | The producers and the report task share `data` and `count` with no lock, on a dual-core chip | The report task can `free` a buffer while a producer is inside `realloc` on it: double free, use after free, heap corruption and a panic that is hard to reproduce. Readings added between the calculation and the clear are lost. It did not happen in the 180 s runs, but the window opens every 2 s | One mutex. Producers hold it for one push; the report task takes the statistics and clears both buffers under a single lock, then prints after releasing it |

### FreeRTOS use and C

| # | What is wrong | What it leads to after a week without reboot | Fix |
|---|---|---|---|
| 7 | Tasks are created with `xTaskCreate` (stacks from the heap), results not checked | A failed creation goes unnoticed: a sensor or the report is simply missing | `xTaskCreateStatic` and `xSemaphoreCreateMutexStatic`, handles checked with `configASSERT` |
| 8 | Stack sizes 8192 / 8192 / 4096 were never measured | About 17 KB of RAM that is never used | Sized from the high-water marks (below) |
| 9 | Delays are raw ticks (`10`, `5`, `300`) | Changing `CONFIG_FREERTOS_HZ` silently changes the sensor timing | `pdMS_TO_TICKS` with named constants |
| 10 | `vTaskDelay(2000)` waits 2 s *after* the work | The report period is 2 s plus the work time, so reports drift further from schedule all week | `vTaskDelayUntil` |
| 11 | `printf(report)` uses data as the format string, and `sprintf` has no length limit | Harmless with today's constant names; a `%` or a longer name would mean garbage output, a crash or a buffer overflow | Literal format strings, no intermediate buffer |
| 12 | The two sensors' statistics code is duplicated, with magic start values `1000` / `-1000` | A fix applied to one copy only; wrong results for values outside that range | One function in `reading_buf`, starting from the first reading |

## Design choices

**When a buffer is full, the oldest reading is overwritten** and counted as `dropped`. A report should describe the most recent conditions, and a sensor task must never block or stop because the report is late.

With the current timing the buffers never fill: temperature produces about 20 readings per report and humidity about 40. A humidity hang (3 s) can empty one report period, so temperature then holds about 40, but a hang is too short to do that twice in a row. `dropped` stayed 0 in the logs; the overwrite path is covered by the [host test](test/host/test_reading_buf.c).

**Behaviour kept:** two producers and one report task at the same priority, same value ranges and timing, a report every 2 s, "No data yet" (and nothing cleared) when a sensor has no readings, and the same report text. **Changed on purpose:** the report line ends with both heap numbers, a second line shows stack and dropped counts, and the period no longer drifts.

**"No heap after startup" has one condition.** `printf` creates its lock on the heap the first time it is used. Today that happens during startup, through ESP-IDF's own log lines. With the log level set to None or Warning it would happen at the first report instead.

## Stack sizes

Bytes, from `uxTaskGetStackHighWaterMark` (the smallest free amount seen):

| Task | Before: size / free / used | After: size / free / used |
|---|---|---|
| `temp` | 8192 / 7520 / 672 | 1536 / 888 / 648 |
| `hum` | 8192 / 7524 / 668 | 1536 / 888 / 648 |
| `report` | 4096 / 3112 / 984 | 2048 / 1112 / 936 |

Each new size keeps more than the used amount again as margin. The static stacks are neighbours in memory, so `CONFIG_FREERTOS_WATCHPOINT_END_OF_STACK=y` makes an overflow panic at once.

## Build, test, lint

```powershell
idf.py build                    # in an ESP-IDF v6.1.1 environment
idf.py -p COM5 flash monitor
powershell -File test\host\run.ps1   # host tests of reading_buf (needs gcc)
powershell -File tools\lint.ps1      # clang-tidy
```

### Reproducing the "before" log

1. In [main/CMakeLists.txt](main/CMakeLists.txt) change `SRCS "main.c"` to `SRCS "main-to-refactor.c"`. Both files define `app_main()`, so only one can be compiled.
2. The original prints neither the minimum free heap nor stack marks. For the capture, these lines were added temporarily and then removed, so the committed original is unchanged:

```c
static TaskHandle_t h_temp, h_hum; // after the buffer pointers

// in report_task, right after vTaskDelay
printf("[instr] free=%u min_free=%u stack_free temp=%u hum=%u report=%u\n",
       (unsigned)esp_get_free_heap_size(), (unsigned)esp_get_minimum_free_heap_size(),
       (unsigned)uxTaskGetStackHighWaterMark(h_temp), (unsigned)uxTaskGetStackHighWaterMark(h_hum),
       (unsigned)uxTaskGetStackHighWaterMark(NULL));

// in app_main: pass &h_temp and &h_hum as the last argument of xTaskCreate
```

## Layout

```
main/main.c                 tasks, mutex, report (refactored)
main/main-to-refactor.c     the original, unchanged
components/reading_buf/     fixed-size ring buffer and statistics, plain C
test/host/                  tests for reading_buf on the PC
docs/logs/                  serial logs before and after
tools/lint.ps1              clang-tidy runner
```
