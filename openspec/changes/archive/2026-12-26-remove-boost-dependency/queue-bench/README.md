# Queue dequeue paths (task 6.2 measurement)

`bench_tokens.cpp`: 2,000,000 ints per run, 1 or 4 producers, one consumer.
GCC 14, `-O2 -DNDEBUG`, container (not CPU-pinned, so noisy). Two repetitions.

| Producers | Run | implicit (Mops/s) | explicit producer token + consumer token | explicit producer token + bulk(16) | implicit + bulk(16) |
|---|---|---|---|---|---|
| 1 | 0 | 10.28 | 13.87 | 25.24 | 27.05 |
| 1 | 1 | 7.75 | 13.11 | 25.31 | 18.82 |
| 4 | 0 | 12.55 | 19.39 | 52.09 | 33.05 |
| 4 | 1 | 16.67 | 27.55 | 59.06 | 54.44 |

Reading: bulk dequeue gives the largest gain (about 2 to 3 times over the
implicit single-item path). Tokens give about 1.3 to 1.6 times.

Decision (task 6.2):
- Bulk dequeue is used. `async_queue` takes a batch into a consumer-side pending
  deque under a mutex. The mutex is released before handlers run, so `dequeue()`
  is safe from any thread, and leftovers from a handler that returns false keep
  their order.
- Producer and consumer tokens are not used. A producer token belongs to one
  thread, and `enqueue()` has no per-thread state, so a token per producer would
  need thread-local storage tied to the queue's lifetime.
- The mutex is a cost not in the table above. The table measures the queue alone
  with one consumer thread. Re-measure before quoting a number for `async_queue`.
