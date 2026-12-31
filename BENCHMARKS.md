# Benchmarks

First measurements of the local engine, which runs in one process. The work is
simulated and no AI provider is called.

| | |
|---|---|
| Date | 2026-12-31 |
| Processor | AMD Ryzen 5 2600, 6 cores, 12 hardware threads |
| System | Windows 10, MSVC 19.44, Release build |
| Method | Median of 7 rounds after one warm-up, alternating between configurations |

The program ran twice. The tables show the first run. Every median in the second
run was within 6% of it.

To repeat the measurements after a Release build:

```text
build\release\benchmarks\daee_benchmarks.exe
```

## Waiting for other services

48 independent tasks that each sleep for 20 ms, like a short network call.

| Configuration | Median (ms) | Range (ms) | Speedup |
|---|---|---|---|
| Sequential | 982.2 | 973.7 to 1005.8 | 1.00x |
| 1 thread | 976.7 | 973.3 to 990.2 | 1.01x |
| 2 threads | 488.0 | 487.1 to 495.3 | 2.01x |
| 4 threads | 244.5 | 243.5 to 252.2 | 4.02x |
| 8 threads | 124.6 | 122.0 to 126.1 | 7.89x |
| 16 threads | 62.4 | 61.9 to 63.1 | 15.75x |
| 48 threads | 21.2 | 21.0 to 21.3 | 46.30x |

Sleeping threads need no processor time, so the number of cores does not matter.
This is the best case: a real AI provider would limit how many calls run at once.

## Computing

96 independent tasks that each keep one core busy for about 3 ms.

| Configuration | Median (ms) | Range (ms) | Speedup |
|---|---|---|---|
| Sequential | 302.1 | 299.7 to 309.5 | 1.00x |
| 1 thread | 308.9 | 299.9 to 324.6 | 0.98x |
| 2 threads | 154.3 | 149.3 to 157.8 | 1.96x |
| 4 threads | 77.9 | 76.9 to 80.3 | 3.88x |
| 6 threads | 53.4 | 51.9 to 57.1 | 5.66x |
| 8 threads | 42.8 | 42.2 to 43.1 | 7.06x |
| 12 threads | 29.1 | 28.9 to 32.5 | 10.39x |
| 24 threads | 29.1 | 28.9 to 32.4 | 10.38x |

The time stops improving at 12 threads, the number the processor can run at once.
Going from 6 to 12 threads helps unusually much here, because the test loop
leaves much of each core unused. Real computations usually gain less.

## Dependencies

The five-task investigation workflow, with each task sleeping for 20 ms.

| Configuration | Median (ms) | Range (ms) | Speedup |
|---|---|---|---|
| Sequential | 101.5 | 100.3 to 104.2 | 1.00x |
| 1 thread | 102.4 | 100.3 to 104.6 | 0.99x |
| 2 threads | 82.2 | 80.5 to 84.1 | 1.23x |
| 8 threads | 82.4 | 80.6 to 84.1 | 1.23x |

Four of the five tasks must run one after another, so the limit is 5 / 4 = 1.25x.
More threads cannot change that.

## Scheduling policy

20 single tasks and a chain of 10. Each sleeps for 20 ms, and at most 4 are active.

| Policy | Median (ms) | Range (ms) | Speedup |
|---|---|---|---|
| FIFO | 305.3 | 303.3 to 315.3 | 1.00x |
| Longest chain first | 205.1 | 202.3 to 210.2 | 1.49x |

This workflow was chosen to show the difference. Many workflows gain less or
nothing.

## Engine overhead

10,000 independent tasks that do nothing, so all of the time is the engine's own.

| Configuration | Median (ms) | Range (ms) | Per task (µs) |
|---|---|---|---|
| Sequential | 4.8 | 4.7 to 5.9 | 0.5 |
| 1 thread | 10.1 | 9.3 to 16.0 | 1.0 |
| 4 threads | 22.6 | 12.7 to 23.1 | 2.3 |
| 12 threads | 31.0 | 30.0 to 32.5 | 3.1 |
| 4 threads, queue of 64 | 22.9 | 18.1 to 24.0 | 2.3 |

For such tiny tasks, threads make the engine slower: they spend their time
handing over work instead of doing it. For a task that takes 20 ms, 3 µs is
about 0.015%.

## What these numbers do not show

- Real AI calls, networks, databases or several machines
- Large inputs or outputs, which are copied for each dependent
- Memory use
- Performance on Linux or on other processors
