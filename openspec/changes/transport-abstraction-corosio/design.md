# Design

## Context

Networking is spread across the connect layer. `transport_otp_connection.hpp`
and `.hxx` define a `connection<Handler, Alloc>` template that already carries
the socket logic; `transport_otp_connection_tcp` and `_uds` specialize it.
`basic_otp_node` and `basic_otp_mailbox` are templated on `<Alloc, Mutex>` and
reach the sockets through `io_service`-style objects. About 110 Asio references
sit across roughly 20 files, most of them in the connect layer and in
`util/async_queue.hpp`, `util/async_wait_timeout.hpp`, and `util/timeout.hpp`.
The public API is callback-based. See proposal.md for motivation and
specs/node-transport/spec.md for the required behavior.

## Goals / Non-Goals

**Goals:**
- One transport concept that both backends satisfy, with the connection layer
  written once against it.
- Backend chosen at build time, with no runtime dispatch in the data path.
- The `asio` backend keeps its current observable behavior.

**Non-Goals:**
- Choosing a default backend for release. That is deferred until the `corosio`
  backend passes the suite (see Open Questions).
- Changing the wire protocol or the Erlang distribution handshake.
- Supporting more than one backend in the same binary.

## Decisions

**D1. Template policy, not virtual interface.** The transport is a template
parameter, `basic_otp_node<Alloc, Mutex, Transport>`, with `Transport` defaulting
to a single alias, `eixx::default_transport`, that CMake sets from the backend
option. A virtual interface was rejected: coroutine and callback operations do
not share a signature, and virtual dispatch on every read or write adds cost
the library does not need. Compiling both backends into one binary was rejected
because it duplicates symbols and invites ODR violations.

**D2. Constraints via C++20 concepts.** The transport concept is a C++20
`concept` listing the operations in the spec. A missing operation then produces
a readable diagnostic at the point of instantiation. This is why the Corosio
backend's C++20 floor is acceptable: the concept needs it anyway.

**D3. One internal model: coroutines.** The connection layer is written as
coroutines against the concept. The `corosio` backend provides awaitables
directly. The `asio` backend wraps its existing operations as awaitables
through `asio::use_awaitable`. The public callback API for the `asio` backend
is kept as a thin adapter over the coroutine core, so existing callers see no
change. The public API for the `corosio` backend is coroutine-based and is
documented as breaking.
Alternative: keep the connection layer callback-based and adapt Corosio back to
callbacks. Rejected, because it would discard the main benefit of Corosio and
make the new backend harder to reason about than the one it replaces.

**D4. Separate backend directories, one header per backend.** Backend code lives
in `include/eixx/connect/transport/asio/` and `.../corosio/`, with a shared
`transport/concept.hpp`. Files outside `transport/` never include backend
headers directly. This keeps `#if` conditionals out of the connection code.

**D5. UDS: backend-native where available, POSIX otherwise.** The `asio` backend
keeps `asio::local::stream_protocol`. The `corosio` backend uses Corosio's UDS
support if it has one, and a small POSIX implementation (`AF_UNIX` socket, driven
by the same event loop) if it does not. The POSIX implementation is selected by
the backend, not by the user, so the spec scenario for UDS holds either way.

**Checked (task 5.1):** Corosio at commit cb2445182ce848bc436d6a47a49758a47899af1d
has UDS support: `boost::corosio::local_stream_socket` (async connect, read, write,
close), `local_stream_acceptor` (`bind`, `listen`, async `accept`), and
`local_endpoint` built with `make_local_endpoint(path)`. The `corosio` backend
therefore uses it, and the POSIX fallback is not needed.

On systems without POSIX sockets (Windows), UDS is excluded from the build, not
emulated. CMake sets `EIXX_HAS_UDS` (0 or 1) for every target. The UDS types, the
UDS connection and the `transport` concept's `uds_stream` requirement are left
out when it is 0. Configuration still succeeds.

**D6. The `asio` backend uses standalone Asio, not Boost.Asio.** This keeps the
`asio` backend available after Boost is removed from eixx (see
`remove-boost-dependency`). Standalone Asio is header-only and uses the same
`asio::` API, so the code moves with little change. The minimum version is the
first standalone release with `use_awaitable`, confirmed when task 3.2 runs.
The `corosio` backend needs neither Boost nor Asio.

## Risks / Trade-offs

- **Corosio is in beta** → Pin the Corosio version in CMake, and keep the backend
  behind the option so the default path does not depend on it.
- **The coroutine core changes the internal structure of the connection layer**,
  which could alter the `asio` backend's timing or ordering → Keep the existing
  test suite as the regression gate for the `asio` backend. Add tests that
  check message ordering before the refactor starts.
- **Breaking API for Corosio users** → Document it in the release notes and the
  README. The `asio` default keeps existing callers working.
- **Duplicated UDS code in the POSIX fallback** → Keep it small and test it
  against the same suite as the `asio` UDS path.
- **Template compile time grows with two backends in the tree** → Only the
  selected backend is compiled, so the cost applies to one configuration at a
  time.

## Migration Plan

1. Land the concept, the `asio` backend behind it, and the coroutine core. The
   default stays `asio`. The suite must pass unchanged.
2. Add the `corosio` backend and its tests. CI runs both backends.
3. When the `corosio` backend passes the full suite, decide whether to change
   the default. That decision is separate from this change.

Rollback: set the backend option back to `asio`. No wire or on-disk format
changes, so nodes built with either backend interoperate.

## Open Questions

- **Default backend at release** (deferrable): decided after step 2, based on
  test results and the state of Corosio's beta. It does not change the spec or
  the task breakdown, since both backends are built either way.
- **Whether Corosio ships UDS support**: resolved. Corosio has it (see D5), so
  the POSIX fallback is not built.
