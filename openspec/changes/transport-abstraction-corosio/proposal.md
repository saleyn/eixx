# Proposal

## Why

All node networking is currently written against Boost.Asio, with callback-style
async handlers in the public API. Corosio provides coroutine-native networking
that fits the C++26 direction of the project, but it is in beta and its API may
change. Replacing Asio outright would couple eixx to an unproven library, so the
networking layer needs a transport abstraction that lets the backend be chosen
at compile time and lets Asio remain available during the transition.

## What Changes

- Introduce a transport concept that the OTP connection, node, and mailbox code
  is written against: connect, accept, read, write, close, and timer operations.
- Wrap the existing Boost.Asio code as one backend that satisfies the concept.
- Add a Corosio backend for TCP connections, acceptors, and timers.
- Add a POSIX backend for Unix domain sockets, replacing the Asio-based UDS
  transport.
- Select the backend at compile time through a CMake option that sets the
  transport template argument. Default backend is decided in design.md.
- **BREAKING**: the public async API changes from callback handlers to
  coroutines when the Corosio backend is selected. The Asio backend keeps the
  existing callback API.
- Depends on `cpp26-migration`, which must land first.

## Capabilities

### New Capabilities
- `node-transport`: the transport concept, the set of backends, and the
  compile-time selection between them.

### Modified Capabilities
<!-- None. No existing specs under openspec/specs/. -->

## Impact

- **Code**: `include/eixx/connect/` (about 2,600 lines), `include/eixx/util/`
  (`async_queue.hpp`, `async_wait_timeout.hpp`, `timeout.hpp`),
  `src/basic_otp_node_local.cpp`, `src/server.hpp`, and the tests that exercise
  them (`test/test_mailbox.cpp`, `test/test_node.cpp`, `test/test_async_queue.cpp`).
- **Dependencies**: Corosio and Capy fetched by CMake when that backend is
  selected. The Asio backend uses standalone Asio, not Boost.Asio, so that
  backend does not depend on Boost (see `remove-boost-dependency`).
- **APIs**: the async interface changes shape for users who select Corosio.
- **Unverified**: whether Corosio supports Unix domain sockets. The POSIX backend
  is the plan regardless; this only affects whether a Corosio UDS path is added.
