# Multithreaded Producer-Consumer Task Processing System

A C++17 task pipeline: producer threads create tasks, a bounded thread-safe queue holds them, and consumer threads process them. The program benchmarks 1, 2, 4 and 8 consumers and checks that every task is processed exactly once.

## Design

- `BoundedQueue<T>` (`src/task_queue.h`): a mutex plus two condition variables (`not_full`, `not_empty`). Producers block when the queue is full and consumers block when it is empty, so no thread busy-waits.
- Shutdown: producers finish and are joined, then the queue is closed. Consumers drain the remaining tasks, `pop` returns false, and they exit.
- A task is a CPU-bound hash loop whose result depends only on the task id, so the total checksum is the same whichever thread runs a task.

## Metrics

- Throughput (tasks per second), speedup and efficiency against a single-threaded serial baseline.
- End-to-end latency per task (creation to completion): average, p95 and max.

## Validation

- Every task id is seen exactly once.
- The checksum of all results equals the serial checksum.
- `tests/queue_test.cpp` covers FIFO order, close behaviour, waking a blocked consumer, and a 4 producer / 4 consumer stress run.

## Build

```bash
mkdir build && cd build
cmake ..
make
ctest
./pipeline                 # defaults: 2 producers, 5000 tasks each, capacity 64
./pipeline 2 5000 64 20000 # producers, tasks per producer, capacity, work size
```

## Results

Machine: (CPU, cores, OS)

| Consumers | Time (s) | Tasks/s | Speedup | Efficiency | Avg (ms) | P95 (ms) | Max (ms) |
|---|---|---|---|---|---|---|---|
| serial | | | 1.00 | - | | | |
| 1 | | | | | | | |
| 2 | | | | | | | |
| 4 | | | | | | | |
| 8 | | | | | | | |

## Notes

(Write your own observations after running on your machine: where throughput stops improving, what happens to latency, queue capacity effects.)
