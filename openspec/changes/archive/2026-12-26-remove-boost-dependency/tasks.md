# Tasks

## 1. Inventory and baseline

- [x] 1.1 List every Boost include and `boost::` use in `include/`, `src/`, and `test/` in the change, grouped by file; verify the list matches `grep -rn "boost" include src test` in count
- [x] 1.2 Record the Boost.Test pass count of the full suite on the current code as the baseline; verify the count and the log are saved in the change

## 2. Test framework

- [x] 2.1 Add Catch2 fetching to `test/CMakeLists.txt` at a pinned version, replacing the Boost.Test targets; verify configure fetches Catch2 on a machine without it installed
  - Done: `test/CMakeLists.txt` pins Catch2 `v3.16.1` (`EIXX_CATCH2_TAG`) and fetches it. The test targets link `Catch2::Catch2WithMain`; `BOOST_TEST_DYN_LINK` is gone. Verified: the builder container has no Catch2 (`/usr/include/catch2` absent), and a configure from a fresh build directory fetched it.
- [x] 2.2 Port the test files from `BOOST_AUTO_TEST_CASE` and `BOOST_CHECK*` to Catch2; verify the Catch2 pass count equals the baseline from 1.2
  - Done: the counts match the Boost counts on the same tree, not the 1.2 numbers, which predate later tests (`catch2-baseline.md`): test-eterm 73/1775, test-connect 3/1500022, test-lockfree 2/33005. The 1.2 abort in `test_async_queue` (bad_weak_ptr) is fixed by group 3. `ctest` runs `test-eterm` without the Boost-only `-l message` option.

## 3. Standard-library replacements

- [x] 3.1 Replace `boost::system::error_code`, `boost::function`, `boost::shared_ptr`, and `enable_shared_from_this` with their standard equivalents across the public API and internals; verify the build succeeds and the suite passes
  - Public API done: `async_queue` handlers, mailbox receive and match handlers, and the node `on_disconnect` callback take `std::error_code`; `boost::function`, `boost::shared_ptr`, and `enable_shared_from_this` are std everywhere in `include/`. `util/error.hpp` converts Asio codes at the boundary (`to_std_error`), and the asio transport adapter uses it. Tests and `src/test_node.cpp` updated.
  - Done (after the connection-layer move): the internal Asio-facing handlers in the TCP/UDS connection and `basic_otp_connection` use `std::error_code` and `::asio`. The only Boost left in `include/`, `src/`, and `test/` is `src/server.hpp` (group 7).
  - Removed unused `util/timeout.hpp` and `util/async_wait_timeout.hpp` (no callers).
- [x] 3.2 Replace `boost/bind`, `boost/variant`, `boost/thread`, `boost/filesystem`, `boost/posix_time`, and the version checks; verify the build succeeds and the suite passes
  - Done: `boost/bind` removed (unused include). `boost/variant` only in a comment. `sync.hpp` uses `std::mutex` only; the pre-C++11 branch was removed. `test_async_queue` uses `std::thread`. `basic_otp_node_local.cpp` uses `std::filesystem::path`. The reconnect timer is `steady_timer` with `std::chrono`. Version gates keep the modern branch. The container build and all three test binaries pass.
- [x] 3.3 Replace `boost/endian`, `boost/spirit` endian, `boost/interprocess` atomics, `boost/concept_check`, `boost/unordered_map`, and `boost/algorithm/string`; verify the build succeeds and the suite passes
  - Done: endian helpers use `std::endian` and a byte reversal; the atomic wrapper uses `std::atomic_ref`; `hashtable.hpp` uses `std::unordered_map`; `boost/concept_check` and `iterator_concepts` were include-only and are removed; `iequals` is replaced by `iequals_ascii` in `util/common.hpp`. `BOOST_ASSERT` and `BOOST_STATIC_ASSERT` are `assert` and `static_assert` in `include/` and `src/` (not tests, which group 2 covers). Design D1 gained the rows that were missing. Build and tests pass in the container.
- [x] 3.4 Write the migration notes for each public type change in D2, with a before and after example per type; verify each example compiles against the new headers
  - Done: `migration-notes.md`, with examples in `migration-examples/examples.cpp`, which compiles with `g++ -std=gnu++26 -fsyntax-only` in the container.

## 4. Asio backend

- [x] 4.1 Switch the `asio` backend to standalone Asio, blocked until `transport-abstraction-corosio` task 3.2 is complete; verify the `asio` backend builds with no Boost.Asio header and the suite passes
  - Done: `transport-abstraction-corosio` 3.2 is complete. The library, tests, and `src/` (except the unbuilt `src/server.hpp`) use `::asio`. A build with `/usr/include/boost` hidden passes (`c5`): `test-eterm` 76 cases / 1783 assertions, `test-connect` 4 / 1500144, `test-lockfree` 3 / 33010.
- [x] 4.2 Remove `boost/asio` includes from the remaining files; verify the scan from 1.1 finds no Asio include
  - Done: `src/server.hpp` was deleted (user decision; tracked in git, so it can be restored). The scan finds no `boost/asio` in the source.

## 5. Pool allocator

- [x] 5.1 Implement the allocator type in `alloc_pool.hpp` and `alloc_pool_st.hpp` on `std::pmr` pool resources, keeping the type names; verify the suite passes
  - Done: `include/eixx/alloc_pmr.hpp` holds `pmr_pool_allocator<T, Sync>` (static pmr pool resource; `Sync` picks the synchronized or unsynchronized variant). `alloc_pool.hpp` and `alloc_pool_st.hpp` keep the `allocator_t` name as typedefs over it. The class has an explicit `rebind`, because the `bool` parameter stops automatic rebinding. `test_eterm_refc` now uses `eixx::allocator_t`.
  - Found while testing: `marshal::ref::operator==` compared the whole blob with `memcmp`, which reads uninitialized padding. Boost's pool happened to return zeroed memory, and the pmr pool did not, so four ref-equality checks failed. Fixed by comparing node, len, creation, and the first len ids. `test-eterm` passes (container GCC 14).
- [x] 5.2 Run the allocation benchmark in `test/test_perf.cpp` against the Boost pool and the replacement with the same compiler and build type; verify the replacement is within 10 percent, or record the result and switch to the D3 fallback in the design before continuing
  - Done, with a change of benchmark: `test/test_perf.cpp` includes `alloc_std.hpp` first, so it measures `std::allocator`, not the pool. A dedicated churn benchmark is in `pool-bench/`, run under callgrind. Result: the pmr pools use far fewer instructions than the Boost pools (about 9-13 million against about 5.1 billion), so the gate passes and the D3 fallback is not needed. Caveat: the cause of the gap is not profiled, and memory footprint is not measured.

## 6. Async queue

- [x] 6.1 Vendor `concurrentqueue.h` and `LICENSE.md` from commit `f8ea55c7e889fe9ba009eee166283ea24a531001` under `third_party/concurrentqueue/`, and add an entry to `NOTICES` naming that commit and its Simplified BSD or Boost 1.0 license; the license was checked at this commit and is compatible with Apache-2.0. Verify the two files match the upstream commit byte for byte and the `NOTICES` entry names the commit
- [x] 6.2 Add the allocator traits struct that routes block allocation through eixx's `Alloc`, and the wrapper that gives `async_queue` the batch-dequeue interface, non-blocking; verify a counting-allocator test shows block allocations go through `Alloc`
  - Done: `include/eixx/util/lockfree_queue.hpp` has the traits struct (block headers store the size; blocks come from a default-constructed `Alloc`), the wrapper, and `pop_bulk` (`try_dequeue_bulk`). `test/test_lockfree_queue.cpp` (target `test-lockfree`) shows, with a counting allocator, that allocations and frees match.
  - Done: `async_queue` dequeues in batches into a consumer-side `m_pending` deque, guarded by a mutex that is released before any handler runs. Items are handed out in order even when a handler returns false mid-batch. Producer and consumer tokens are dropped (design D4). `test_async_queue_pending_batch_keeps_order` covers the order across the pending buffer. `test-eterm` 73 cases / 1775 assertions, `test-connect` 4 cases / 1500144 assertions, `test-lockfree` 2 cases / 33005 assertions; all exit 0 in the GCC 14 container.
  - Blocking dequeue is not provided: no caller needs it. Waiting is done by `async_dequeue` on a timer, and the mailbox `receive()` is documented as non-blocking. The design D4 clause was removed.
  - Stateful allocators are not honored: the traits are static, so block allocations use a default-constructed `Alloc`.
- [x] 6.3 Replace the Boost queue in `util/async_queue.hpp` with the vendored queue, keeping the public interface; verify `test_async_queue` passes, including a stalled-consumer case, and record throughput before and after
  - Done: `async_queue` uses `lockfree_queue`; the public interface is unchanged except that the allocator argument is now unused (kept for source compatibility). `test_async_queue_stalled_consumer` enqueues 500,000 elements with no consumer, then checks order. `test-connect` passes (container GCC 14). Throughput: `queue-throughput.md`, 3-6x faster than the Boost queue.
- [x] 6.4 Remove `boost/lockfree` includes; verify the scan from 1.1 finds none in `async_queue.hpp`
  - Done: `grep -rn "boost/lockfree\|boost::lockfree" include src test` finds no matches.

## 8. Build and continuous integration

- [x] 8.1 Remove the Boost find-package logic and Boost link targets from `CMakeLists.txt`, `src/CMakeLists.txt`, and `test/CMakeLists.txt`; verify configure and build succeed with Boost uninstalled
  - Done: the `find_package(Boost)` block, the Boost compile definitions, the Boost include and link directories, and the Boost link targets are removed. Also removed: `BOOST_REQUIRE` in `src/test_node.cpp` and `Requires: boost` in `eixx.pc.in`. Verified: configure and build of a fresh tree (`c5`, GCC 14) with `/usr/include/boost` hidden by an empty mount, and all three test binaries pass.
- [x] 8.2 Remove Boost from the GitHub Actions workflow and its package install steps; verify all four matrix jobs pass without Boost
  - Done: `libboost-all-dev` and the Boost flags are removed from `.github/workflows/ci.yml`. GitHub Actions run 51964183696 on PR 56 (merge commit d92be43) passed all six jobs with no Boost installed. The four required matrix jobs are part of those six.
- [x] 8.3 Run the source scan for `boost/` and `boost::` across `include/`, `src/`, and `test/`; verify it finds no matches
  - Done: the scan of `include/`, `src/`, and `test/` finds no `boost/` or `boost::` after `src/server.hpp` was deleted.

## 9. Documentation and release

- [x] 9.1 Update the README to list the remaining dependencies (standalone Asio when the `asio` backend is selected, Catch2 for tests) and remove Boost; verify the documented build command runs as written with no Boost installed
  - Done: the README lists standalone Asio, Catch2, erl_interface and OpenSSL, and says Boost is not required. Verified: `make bootstrap toolchain=gcc build=Release generator=ninja` followed by `make`, run on a copy of the repo with `/usr/include/boost` hidden, configures, builds, and links.
- [x] 9.2 Add release notes for the public type changes from D2, linking the migration notes from 3.4; verify the notes list every changed public type
  - Done: `CHANGELOG.md` (Unreleased, Breaking changes) lists the error codes, callbacks and handler types, pointer typedefs, `allocator_t`, the two removed headers, and the unused `async_queue` allocator argument. These match the sections of `migration-notes.md`. The node `io_service` constructors are listed as unchanged, pending group 4.

## Workflow follow-up

- Archive the change after review.
