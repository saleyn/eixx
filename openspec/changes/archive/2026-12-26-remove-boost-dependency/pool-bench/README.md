# Pool allocator benchmark (task 5.2)

Source: `bench_alloc.cpp` in this folder. Churn workload: 4096 live slots, each
step frees the slot's block and allocates a block of 8 to 247 chars, with 20,000
steps, then frees all slots. Both allocators run the same sequence, and the
checksum is identical in every run.

Measured with callgrind (`valgrind --tool=callgrind`, valgrind 3.24.0), built in
the eixx GCC 14 container with `g++ -O2 -DNDEBUG -std=gnu++26`:

| Allocator | Instructions (Ir) |
|---|---|
| `boost::fast_pool_allocator<char>` (multi-threaded, default mutex) | 5,102,872,641 |
| `eixx::pmr_pool_allocator<char, true>` | 12,898,472 |
| `boost::fast_pool_allocator<char, new_delete, null_mutex>` (single-threaded) | 5,100,159,428 |
| `eixx::pmr_pool_allocator<char, false>` | 9,218,545 |

Result: both pmr variants are far below the Boost pool, so the 10 percent gate
in the spec passes and the D3 fallback is not needed.

Caveat: this workload allocates blocks of several sizes, and Boost's
`fast_pool_allocator::allocate(n)` for n > 1 uses its ordered-allocation path.
That path is the likely reason for the gap, but this was not profiled. Only the
mixed-size workload was measured. Memory footprint was not measured.
