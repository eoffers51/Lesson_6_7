# Lesson 6.7 – Heap, Dynamic Memory and Refactoring

## Assignment

Refactor the weather station code: `main-to-refactor.c` (ESP-IDF, ESP32-S3).

### What the code does

Two "sensors" (temperature and humidity, simulated with `esp_random()`) store readings in their own buffers in dynamic memory. Every 2 seconds, a report task prints the average, minimum and maximum for each sensor to the serial monitor and clears the buffers. The code compiles and seems to work at first glance, but it contains anti-patterns in memory management, synchronization and FreeRTOS usage.

### What you need to do

1. Find the problems in the code. For each one, write a short note covering:
   - what's wrong;
   - what it will lead to on a device that runs for a week without a reboot;
   - how you fixed it.
2. Fix the code while keeping its behavior: two producers, one report task, a report every 2 seconds.
3. After startup, there must be no `malloc` / `realloc` / `free` at all. Use fixed-size buffers, and decide what to do when a buffer is full.
4. Data shared between tasks must be protected.
5. Tasks (and synchronization objects, if any) must be created statically, without the heap.
6. Size each task's stack using `uxTaskGetStackHighWaterMark`, and show the values before and after.
7. Add free heap and the minimum free heap over the whole runtime to the report. Submit the serial monitor log from before and after the refactoring: after the refactoring, these numbers must stay the same.