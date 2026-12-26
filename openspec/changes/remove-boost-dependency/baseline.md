# Boost.Test baseline (task 1.2)

Build: current `master` tree (C++26, Release), GCC 14 (`localhost/eixx-builder-gcc14`),
Boost from the Debian container. Full output: `baseline-boost-run.log`.

| Binary | Result |
|---|---|
| `test-eterm` (module `test_eterm`) | 67 test cases: 66 passed, 1 passed with warnings. 754 of 754 assertions passed. Exit 0. This is the binary ctest runs. |
| `test-connect` (module `test_async_queue`) | 2 test cases: `test_async_queue_concurrent` passed (1 of 1 assertion). `test_async_queue` aborted (10 of 11 assertions passed, then `boost::wrapexcept<boost::bad_weak_ptr>` at `test/test_async_queue.cpp:65`). Exit 201. |
| `test-perf` | Benchmark output only; no Boost.Test cases. Exit 0. |

Pre-existing failure: `test_async_queue` aborts on the unchanged tree. It is not caused
by this change. Task 2.2 must decide whether to fix it or record it as a known failure.
