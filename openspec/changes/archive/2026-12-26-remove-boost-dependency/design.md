# Design

## Context

Boost enters eixx in about 40 include lines across `include/eixx/`, `src/`, and
`test/`. Most uses are for facilities with standard equivalents in C++26. Four
areas have no direct standard equivalent and need a chosen replacement: the
pool allocator, the lock-free queue, the property-tree configuration in
`src/server.hpp`, and Boost.Test. Asio is covered by the transport change. See
proposal.md for motivation and specs/build-dependencies/spec.md for the
required behavior.

## Goals / Non-Goals

**Goals:**
- No Boost headers or libraries in the library, tools, or tests.
- Each replacement is chosen by a stated rule, and the choice is visible in this
  document.
- Public API changes are limited to the standard types listed in D2.

**Non-Goals:**
- Replacing Boost with a different large framework. Each replacement is the
  smallest one that covers the use.
- Changing the Erlang wire protocol or the transport behavior.
- Removing Asio itself. Standalone Asio stays as the `asio` backend's dependency.

## Decisions

**D1. Replacement table.** Each use is replaced as follows:

| Boost use | Replacement |
|---|---|
| `boost/asio.hpp`, timers, `asio::local` | Standalone Asio (transport D6) |
| `boost/system` `error_code` | `std::error_code` (public, D2) |
| `boost/function` | `std::function` (public, D2) |
| `boost/shared_ptr`, `enable_shared_from_this` | `std::shared_ptr`, `std::enable_shared_from_this` (public, D2) |
| `boost/noncopyable` | Deleted copy constructor and assignment |
| `boost/bind` | Lambdas |
| `boost/variant` | `std::variant` |
| `boost/thread`, `thread_group` | `std::thread`, `std::vector<std::thread>` |
| `boost::lock_guard`, `recursive_mutex` | `std::lock_guard`, `std::recursive_mutex` |
| `boost/filesystem/path` | `std::filesystem::path` |
| `boost/posix_time` | `std::chrono` |
| `boost/version.hpp` checks | Removed; the features they gated are always present |
| `boost/endian`, `boost/spirit` endian | Byte-order helpers in `marshal/endian.hpp` using `std::endian` and a byte reversal (no `std::byteswap`, because it does not cover floats) |
| `boost/interprocess/detail/atomic` | `std::atomic_ref` (C++20) |
| `boost/assert`, `BOOST_ASSERT` | `<cassert>` `assert` |
| `boost/static_assert`, `BOOST_STATIC_ASSERT` | `static_assert` |
| `boost/version.hpp` gates in the connection code | Removed; the modern branch is kept |
| `boost/concept_check`, `boost/iterator/iterator_concepts` | Removed; the headers only included, no assertion used them |
| `boost/noncopyable` | Deleted copy constructor and assignment (added to the class) |
| `boost/concept_check` | C++20 `concept` and `static_assert` |
| `boost/unordered_map` | `std::unordered_map`, or the existing `util/hashtable.hpp` where it is already used |
| `boost/algorithm/string` | Small in-tree helpers in `util/string_util.hpp` |
| `boost/pool` allocators | Decision D3 |
| `boost/lockfree/queue` | Vendored `moodycamel::ConcurrentQueue` (D4) |
| `boost/property_tree` in `src/server.hpp` | Decision D5 |
| `boost/test` | Catch2 (Decision D6) |

**D2. Public API uses standard types.** `boost::system::error_code`,
`boost::function`, and `boost::shared_ptr` appear in public signatures. They
change to `std::error_code`, `std::function`, and `std::shared_ptr`. This is the
breaking change in proposal.md, and it is the only public API change this
change makes.

**D3. Pool allocator: `std::pmr` pool resource behind the existing allocator
interface.** eixx's `alloc_pool.hpp` and `alloc_pool_st.hpp` expose a
`char` allocator type. The replacement wraps `std::pmr::unsynchronized_pool_resource`
(single-threaded variant) and `std::pmr::synchronized_pool_resource`
(multi-threaded variant) behind the same type names. If the benchmark gate in
the spec fails, the fallback is an in-tree fixed-size pool, recorded in this
document before it is written. The choice is reversible because the allocator
type name does not change.

**D4. Lock-free queue: vendored `moodycamel::ConcurrentQueue`.** `async_queue.hpp`
uses a lock-free MPMC queue from Boost (capacity 1023, `fixed_sized<false>`, so
it grows as needed). No standard lock-free MPMC queue exists in C++26. The
replacement is Cameron Desrochers' `moodycamel::ConcurrentQueue`, vendored into
the repository under `third_party/concurrentqueue/` at commit
`f8ea55c7e889fe9ba009eee166283ea24a531001` (upstream `master`, committed
2026-11-28). Only `concurrentqueue.h` and `LICENSE.md` are vendored; the blocking
queue and its semaphore are not used. The license is the Simplified BSD license,
with the Boost Software License 1.0 as an alternative, both compatible with
Apache-2.0. The zlib-licensed `lightweightsemaphore.h` is excluded for that
reason. It is header-only, lock-free, unbounded, and has bulk dequeue, which
`async_queue` uses. Producer and consumer tokens are not used: they need per-thread state that
the public API does not have (see `queue-bench/README.md`).
Two adaptations are needed. First, `moodycamel` takes a traits type rather than
a `std` allocator, so the wrapper maps eixx's `Alloc` parameter onto a traits
struct that routes its block allocations through `Alloc`; the traits hook is the
supported extension point. Second, the queue does not block. `async_queue` dequeues in batches into a
consumer-side pending deque, guarded by a mutex that is released before any
handler runs. A handler that returns false leaves the rest of the batch in that
deque, so order is kept and `dequeue()` can be called from any thread. Waiting
is done by `async_dequeue` on a timer, so no blocking dequeue is provided.
Vendoring means the license must match eixx's Apache-2.0. The `LICENSE` file
shipped with the pinned commit is copied into `third_party/concurrentqueue/` and
listed in `NOTICES`, and task 6.1 checks that before the header is committed.
Throughput is measured in task 6.3 and recorded, not gated.

**D5. Server configuration: plain key-value map.** `src/server.hpp` takes a
`boost::property_tree::ptree` in `init`. The replacement takes a
`std::map<std::string, std::string>` of the same keys, and the example that
reads a configuration file parses the file into that map. Property-tree's
nested structure is not needed by the server example, which reads flat keys. If
a nested configuration is later required, it is a separate change.

**D6. Test framework: Catch2.** Catch2 is header-friendly, fetched by CMake at a
pinned version, and has the assertion macros needed to port the existing
`BOOST_CHECK*` calls one to one. Doctest was considered as a lighter option; it
was not chosen because the suite's custom checks are easier to port to Catch2.

## Risks / Trade-offs

- **Public API breaks for callers who use Boost types** → Document the change in
  the release notes and migration notes, with a before/after example for each
  type.
- **`std::pmr` pools may be slower than Boost's pool** → The benchmark gate in
  the spec decides; D3 names the fallback.
- **Vendored code can drift from upstream or carry an incompatible license** →
  Pin the commit, copy its license file, and record both in `NOTICES`. Task 6.1
  blocks the vendoring until the license check passes.
- **The unbounded queue can grow without limit under a stalled consumer** → The
  Boost queue was also unbounded (`fixed_sized<false>`), so this matches current
  behavior. Measured in task 6.3 with a stalled-consumer case.
- **Allocator traits mapping** → The traits struct is tested directly with a
  counting allocator, so block allocations are confirmed to go through `Alloc`.
- **The property-tree change alters the server example's configuration format** →
  Keep the same key names so existing configuration files still work with the
  flat parser.
- **Catch2 changes assertion output** → Accept the change in output format; the
  gate is the pass count, not the output text.
- **Standalone Asio depends on the transport change** → Task 4.1 is blocked until
  `transport-abstraction-corosio` task 3.2 is complete.

## Migration Plan

1. Inventory every Boost use and record it in the change (task 1.1).
2. Convert the test framework first, so the baseline pass count is checked on
   every later step.
3. Replace the standard-library equivalents (D1 rows without a decision).
4. Replace the pool allocator, the queue, and the server configuration in that
   order, each with its own gate.
5. Remove Boost from CMake and CI.

Rollback: each step is a separate commit. Reverting the Boost removal restores
the previous dependency set.

## Open Questions

- **Pool allocator fallback** (deferrable): decided only if the D3 benchmark gate
  fails. Either outcome leaves the spec and the task list unchanged.
