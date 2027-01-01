# Measurements

All measurements were made with v1.0 on one STM32F103C6T6 at 72 MHz. The limit was 5 µs, and the load was 40 µs every 416.5 µs.

## Mode 2, load on, lowest priority

| Run | Average (µs) | Slowest (µs) | Late | Rate |
|---|---|---|---|---|
| 1 | 2.65 | 40.90 | 188 of 2000 | 9.4% |
| 2 | 2.49 | 40.51 | 183 of 2000 | 9.2% |
| 3 | 2.40 | 40.90 | 178 of 2000 | 8.9% |
| 4 | 2.35 | 40.63 | 171 of 2000 | 8.6% |
| 5 | 2.67 | 40.90 | 185 of 2000 | 9.3% |
| 6 | 2.42 | 40.85 | 180 of 2007 | 9.0% |

The fastest response was 0.46 µs in every run.

The display and the flash chip were connected from run 3 on. The main loop checks the elapsed time in milliseconds, so the number of samples varies a little between runs.

## Modes 0 and 1

| Mode | Samples, runs 1 to 6 | Average (µs) | Slowest (µs) | Late |
|---|---|---|---|---|
| 0, load off | 1998, 2000, 2000, 2000, 2000, 1998 | 0.46 to 0.47 | 0.54 | 0 |
| 1, load on, highest priority | 2000, 2000, 2000, 2017, 2001, 2000 | 0.46 | 0.54 | 0 |

## Longer tests

| Mode | Samples | Slowest (µs) | Late |
|---|---|---|---|
| 0, load off | 525,067 | 0.63 | 0 |
| 2, load on, lowest priority | 8,023 | 41.15 | 697 (8.7%) |

Both were made before the display and the flash chip were connected. There is no long test yet for mode 1.

## Does the late rate make sense?

A signal that arrives in the first 35 µs of a 40 µs load has to wait longer than the 5 µs limit. The load repeats every 416.5 µs, and 35 / 416.5 is 8.4%. Interrupt entry and exit add a little to the wait, so the real rate should be slightly higher. The long test gave 8.7%, and the six runs gave 8.6% to 9.4%.

## Why the runs differ

The two timers return to the same relative position only about every 15 seconds. A one-second run sees part of that cycle, so the late rate depends on where it starts. Longer runs are next on my list.
