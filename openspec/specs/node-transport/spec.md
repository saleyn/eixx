# node-transport Specification

## Purpose
Defines how eixx nodes move bytes over the network: the transport operations every backend must provide, the backends available, and how one backend is chosen at build time.

## Requirements

### Requirement: Compile-time backend selection
The build SHALL select exactly one transport backend, `asio` or `corosio`, through a single CMake option. The selected backend SHALL be the transport type used by `basic_otp_node` unless the user explicitly overrides it.

#### Scenario: Default backend
- **WHEN** the project is configured without specifying a backend
- **THEN** the build uses the `asio` backend and its observable behavior is unchanged from the pre-change release

#### Scenario: Corosio backend selected
- **WHEN** the project is configured with the backend option set to `corosio`
- **THEN** the build uses the `corosio` backend and does not compile or link the `asio` backend's transport code

#### Scenario: Unknown backend rejected
- **WHEN** the backend option is set to a value other than `asio` or `corosio`
- **THEN** configuration fails with an error that names the accepted values

### Requirement: Transport operations
Every backend SHALL provide the same set of transport operations: connect, accept, read, write, close, and timer wait, for TCP streams, TCP acceptors, and Unix domain socket streams. Code above the transport layer SHALL depend only on these operations, not on any backend's types.

#### Scenario: Connection layer is backend-agnostic
- **WHEN** the connection layer is compiled against either backend
- **THEN** it refers only to the transport concept and contains no direct reference to a backend's namespace

#### Scenario: Missing operation rejected at compile time
- **WHEN** a backend type does not provide one of the required operations
- **THEN** instantiating the connection layer with that type fails to compile with a diagnostic that names the missing operation

### Requirement: Asio backend preserves existing behavior
The `asio` backend SHALL keep the public callback-based asynchronous API and the wire behavior of the current release.

#### Scenario: Existing tests pass on asio
- **WHEN** the test suite is built and run with the `asio` backend
- **THEN** every test that passed before the change still passes

#### Scenario: Callback API unchanged
- **WHEN** a caller uses the public asynchronous node API with the `asio` backend
- **THEN** the API accepts the same handler signatures as the pre-change release

### Requirement: Corosio backend uses coroutines
The `corosio` backend SHALL expose its asynchronous operations as awaitables, and the public node API built on it SHALL be coroutine-based.

#### Scenario: Operation is awaitable
- **WHEN** a caller awaits a connect, read, or write operation with the `corosio` backend
- **THEN** the caller resumes with the operation's result, or with the error code if the operation failed

#### Scenario: Public API differs from asio
- **WHEN** the project is built with the `corosio` backend
- **THEN** the node's asynchronous interface is coroutine-based, and the change is documented as breaking for callers of the callback API

### Requirement: Unix domain sockets on POSIX
Unix domain socket transport SHALL be available on POSIX systems with every backend. On systems without POSIX sockets (Windows), UDS transport SHALL be excluded from the build with every backend, and configuration SHALL still succeed.

#### Scenario: UDS on POSIX with corosio
- **WHEN** a node connects over a Unix domain socket with the `corosio` backend on a POSIX system
- **THEN** the connection succeeds and exchanges messages with the peer

#### Scenario: UDS on non-POSIX system
- **WHEN** the project is configured on a system without POSIX sockets
- **THEN** configuration succeeds, the UDS transport is left out of the build, and a `uds://` node name fails with an error stating that UDS is not available on this platform

### Requirement: Corosio toolchain floor
The `corosio` backend SHALL require C++20 coroutine support. The project toolchain floor (GCC 14 or later, Clang 17 or later, set by `cpp26-migration`) satisfies this requirement, so the `corosio` backend SHALL NOT lower that floor. Configuration SHALL fail with a clear message when the project is built with an older compiler.

#### Scenario: Supported compiler
- **WHEN** the `corosio` backend is selected with GCC 14 or Clang 17
- **THEN** configuration succeeds and the backend compiles
