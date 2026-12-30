# Changelog

## 1.5 - 2026-12-30

### Breaking changes

- **Compiler floor raised.** eixx now builds in C++26 mode (`-std=c++26`).
  The minimum compilers are **GCC 14** and **Clang 17**, the first releases
  that accept `-std=c++26`. GCC 13 and Clang 16 are rejected at configure
  time with an error that names the required version.
- **CMake 3.31 or later** is required. Earlier CMake releases do not know
  the C++26 flags for Clang. With CMake 4.x, pass
  `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` until `cmake_minimum_required` is
  raised in `CMakeLists.txt`.

- **Standard types replace Boost in the public API.** Handlers and callbacks
  take `std::error_code` instead of `boost::system::error_code`. The
  `basic_otp_node` callbacks, the `async_queue` and mailbox handlers, and the
  `pointer` typedefs use `std::function`, `std::shared_ptr`, and
  `std::enable_shared_from_this` instead of their `boost::` versions. Asio error
  codes map through `eixx::util::to_std_error`. The node constructors take
  `::asio::io_context&` instead of `boost::asio::io_service&`, `io_service()`
  is now `io_context()`, and `create_mailbox` takes `::asio::io_context*`.
  The library uses standalone Asio.
  See [migration notes](openspec/changes/archive/2026-12-26-remove-boost-dependency/migration-notes.md).
- **`eixx::allocator_t` is a `std::pmr` pool allocator.** It is
  `pmr_pool_allocator<char, true>` (`<char, false>` in `alloc_pool_st.hpp`)
  instead of `boost::fast_pool_allocator`. Code that names the Boost type must
  use the eixx name.
- **Removed `util/timeout.hpp` and `util/async_wait_timeout.hpp`.** Neither had
  callers.
- **`async_queue` allocator argument is unused.** It is still accepted for
  source compatibility.
- **Corosio transport (opt-in, `-DEIXX_TRANSPORT=corosio`).** The default
  stays `asio`. With `corosio`, the whole library and its tests build without
  Asio. CMake fetches Corosio and Capy at pinned commits, and the connection
  layer uses them for TCP and UDS. The public types change as follows:
  - `eixx::transport::io_context` is `::asio::io_context` in the `asio` build
    and `::boost::corosio::io_context` in the `corosio` build. The signatures
    that take it change with it: `basic_otp_node(io_context&, ...)`,
    `basic_otp_node::io_context()`, `basic_otp_node::create_mailbox(atom,
    io_context*)`, `basic_otp_mailbox_registry::create_mailbox`,
    `basic_otp_mailbox` (its `io_context*` argument and `io_context()`
    accessor), and `async_queue(io_context&, ...)`.
  - Code that names `::asio::io_context`, `::asio::post`, or other Asio types
    directly does not compile with `corosio`. Use `eixx::transport::io_context`
    and `eixx::transport::post` instead, and the `eixx::transport::spawn` and
    `eixx::transport::task` types for coroutines.
  - Callback signatures do not change: handlers still take `std::error_code`.
    Under `corosio` the backend's error codes are used as they are, so
    `util::to_std_error` is the identity. Code that compares against
    `::asio::error::*` constants must compare against the `std::error_code`
    values the corosio backend returns.
  - `eixx::transport::timer_t` is `boost::corosio::timer` under `corosio`. It
    is internal to the connection layer and to `async_queue`.
  - Behaviour matches `asio`: `post` defers the function to the event loop, and
    the connect and UDS failure callbacks are the same.
  - `test/test_transport_asio.cpp` is not built under `corosio`, since it tests
    the Asio adapters.

- **Boost is no longer required.** CMake does not look for Boost, the CI
  workflow does not install it, and the README lists standalone Asio and
  Catch2 instead. Standalone Asio is fetched by CMake for the `asio` transport.

### Fixed

- Messages sent by an Erlang peer over a connection that eixx opened were
  not delivered when several arrived in one read. The unsigned byte count
  for the next packet wrapped, so the decode loop never ran.
- `basic_otp_mailbox::async_receive` and `async_match` never invoked their
  handlers on a live mailbox, because the closed-mailbox check was inverted.
- `async_queue` delivered a repeated wait one item short when a batch of
  messages split across two dequeues, so a message could be left unread.
- UDS connections failed to connect, because the scheme was not removed
  from the node name before the socket path was used.
- The connection read and write loops are coroutines now. The public
  callback API is unchanged.
- Mailbox links and monitors did not work. Link, unlink, and monitor
  control messages were queued but never applied, so a closing mailbox sent
  no exit signals. The control messages are applied now, when the receiving
  mailbox consumes its queue or closes. `link()` and `unlink()` also sent the
  wrong message type.
- `basic_otp_node::connect(handler, node)` did not compile, because the call
  matched two overloads. It now connects with the default cookie.
- `async_queue::async_dequeue`, and the mailbox calls built on it, could call
  the handler more times than the repeat count when several messages were
  queued. The remaining messages now stay in the queue.
- Programs could not be compiled against an installed eixx, because the
  vendored `concurrentqueue.h` was not installed with the other headers.
- `basic_otp_node::send_monitor` returned a reference to a local, so
  `monitor()` read freed memory.

### Changes

- `basic_otp_mailbox::async_receive()` and `async_match()` wait for one message
  by default. The default repeat count was 0, which never waited, so the handler
  was not called if the mailbox was empty. Pass 0 explicitly to keep that
  behaviour.
- `basic_otp_mailbox::monitor()` returns the monitor reference, so it can be
  passed to `demonitor()`. Existing callers that ignore the result still
  compile.
- Added `docs/linking-and-monitoring.md`, a guide to linking and monitoring
  mailboxes.
- `test-perf` builds on every platform and runs as a ctest smoke test. It
  uses `std::chrono` instead of POSIX `getrusage`, and returns a non-zero
  status when a correctness check fails.

- A UDS connection that fails is now reported through the node's connect
  failure callback. Before, `connect` threw `std::runtime_error`. The connect
  is asynchronous now, so the connect callback runs after the node stores the
  connection.
- Continuous integration moved from Travis CI to GitHub Actions
  (`.github/workflows/ci.yml`). The matrix is GCC 14, GCC 16, Clang 17, and
  Clang 21. `.travis.yml` was removed.
- Fixed `ERL_NEW_PORT_EXT` encoding for ports. The NEW_PORT_EXT branch was
  unreachable when `ERL_V4_PORT_EXT` was defined, so ports with small ids
  were encoded without a tag. Atoms are encoded as `SMALL_ATOM_UTF8_EXT`
  (119) as OTP 27 does.
- Removed the dynamic exception specifications from `src/server.hpp`
  (ill-formed in C++26).
