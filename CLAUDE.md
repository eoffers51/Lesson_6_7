# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

ESP-IDF **v6.1.1** project for an **ESP32-S3-DevKitC-1** clone, WROOM-1 N16R8 (Beetroot Academy homework 6.7 "Heap, Dynamic Memory and Refactoring"). The requirements are graded and are in `TASK.md`. Check changes against it. Earlier lessons used v6.0.2, so don't reuse their activation line.

## Working mode

Claude writes the code for this homework (this overrides the coach-only default), then explains the diff as a lesson, including each design choice `TASK.md` leaves open, such as the buffer-full policy.

## Code layout

- `main/main-to-refactor.c` is the original. Leave it unchanged; the refactored code is `main/main.c`.
- `components/reading_buf/` is plain C (no `esp_*` or FreeRTOS includes) so that `test/host/` can compile it.
- Both files define `app_main()`, so `SRCS` in `main/CMakeLists.txt` lists only one: `main.c`, or the original for a "before" capture.
- The original prints no minimum-free heap or stack high-water marks, which the "before" log needs. Add that instrumentation temporarily and revert it after the capture (the lines are in the README).

## Build / flash

`idf.py` is not on PATH. Activate the IDF env in the same PowerShell call as every `idf.py` command:

```powershell
. C:\Espressif\tools\Microsoft.v6.1.1.PowerShell_profile.ps1 *> $null; idf.py build
```

- Without a `sdkconfig`, run `idf.py set-target esp32s3` first, or the build targets plain esp32.
- `sdkconfig` is gitignored. Settings that must persist (target, 16 MB flash) go in `sdkconfig.defaults`.
- Flash with `idf.py -p COM5 flash` (or use `/build-flash`). Never run `idf.py monitor`: it's interactive and will hang. Capture a timed serial log via `build-ops` instead.
- The sensors are simulated (`esp_random()`), so there is no wiring. All output is the serial log.

## Test / lint

```powershell
powershell -File test\host\run.ps1   # host tests (MinGW gcc)
powershell -File tools\lint.ps1      # clang-tidy, uses build-clang/
```

## Deliverables and repo

- `README.md` holds the per-problem notes (what is wrong, what happens after a week without reboot, the fix), stack high-water marks before and after; full serial logs are in `docs/logs/`. If firmware output or stack sizes change, recapture and update both.
- GitHub repo `eoffers51/Lesson_6_7` (public, `main`, HTTPS remote). Push only when asked.

## Code style

Formatting follows `.clang-format`. A hook applies it to edited `.c`/`.h` files, except the original.
