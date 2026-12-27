# Queue throughput: boost::lockfree::queue vs lockfree_queue (task 6.3)

Benchmark: 2,000,000 int elements per run, split across 1 or 4 producer
threads, one consumer thread. Three repetitions each. Built with GCC 14.4 in
the eixx builder container, `g++ -O2 -std=gnu++26`, Boost 1.83 headers.
Container with no CPU pinning, so the numbers are indicative, not gated.

Old queue: `boost::lockfree::queue<int, allocator<std::allocator<char>>,
capacity<1023>, fixed_sized<false>>` (the type async_queue used before).
New queue: `eixx::util::lockfree_queue<int>` (vendored moodycamel).

| producers | rep | boost (Mops/s) | moodycamel (Mops/s) |
|---|---|---|---|
| 1 | 0 | 14.86 | 17.29 |
| 1 | 1 | 6.88 | 20.91 |
| 1 | 2 | 6.44 | 20.28 |
| 4 | 0 | 4.15 | 24.07 |
| 4 | 1 | 4.28 | 23.90 |
| 4 | 2 | 4.23 | 23.36 |

Result: the new queue is faster in every run, about 3x at 1 producer and about
5-6x at 4 producers.
