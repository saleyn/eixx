# build-dependencies Specification

## Purpose
Defines which third-party libraries eixx depends on to build its library, tools, and tests, and rules out Boost as a dependency.

## Requirements

### Requirement: No Boost dependency
The eixx library, its tools, and its tests SHALL build and run without Boost installed. No source file under `include/`, `src/`, or `test/` SHALL include a header from the `boost/` namespace, except the headers of Corosio and Capy (`boost/corosio/`, `boost/capy/`), which the `corosio` backend uses and which do not need Boost.

#### Scenario: Build without Boost installed
- **WHEN** the project is configured and built on a system with no Boost installation, with each transport backend selected in turn
- **THEN** configuration and build succeed for every backend

#### Scenario: Source scan finds no Boost include
- **WHEN** the repository is searched for `#include <boost/` and `boost::` in `include/`, `src/`, and `test/`
- **THEN** every match refers to Corosio or Capy (`boost/corosio/`, `boost/capy/`, `boost::corosio`, `boost::capy`)

### Requirement: Standalone Asio for the asio backend
The `asio` transport backend SHALL use standalone Asio, at or above the minimum version set in CMake, and SHALL NOT use Boost.Asio. The `corosio` backend SHALL NOT require Asio.

#### Scenario: asio backend uses standalone Asio
- **WHEN** the project is configured with the `asio` backend
- **THEN** the build finds standalone Asio at or above the minimum version and fails with a message naming that version if it is absent or older

#### Scenario: corosio backend has no Asio requirement
- **WHEN** the project is configured with the `corosio` backend and no Asio is installed
- **THEN** configuration and build succeed

### Requirement: Public API uses standard types
The public API SHALL use standard library types wherever it previously used a Boost type. Error reporting SHALL use `std::error_code`, callbacks SHALL use `std::function`, and shared ownership SHALL use `std::shared_ptr`.

#### Scenario: Error code type
- **WHEN** a caller receives an error from a public operation
- **THEN** the error is a `std::error_code`

#### Scenario: Callback type
- **WHEN** a caller stores a completion handler in the public API
- **THEN** the handler is accepted as a `std::function` with the same signature as before the change

### Requirement: Test framework
The test suite SHALL use Catch2 at a version pinned in CMake, fetched during configuration. Every test that passed under Boost.Test SHALL pass under Catch2 with the same assertions.

#### Scenario: Test suite builds with Catch2
- **WHEN** the tests are configured on a system without Catch2 installed
- **THEN** CMake fetches the pinned Catch2 version and the test targets build

#### Scenario: Assertion coverage preserved
- **WHEN** the converted suite runs
- **THEN** the number of test cases that pass is equal to the number that passed under Boost.Test on the same commit

### Requirement: Vendored third-party code
Third-party code that eixx copies into the repository SHALL be placed under `third_party/<library>/`, SHALL be pinned to a specific upstream commit, SHALL include the upstream license file, and SHALL be listed in `NOTICES`. The license of vendored code SHALL be compatible with eixx's Apache-2.0 license.

#### Scenario: Vendored queue is attributed
- **WHEN** the repository is inspected after the change
- **THEN** `third_party/concurrentqueue/` contains the header, its license file, and the pinned commit, and `NOTICES` lists the library with that commit

#### Scenario: Incompatible license blocks vendoring
- **WHEN** the license of a candidate vendored library is not compatible with Apache-2.0
- **THEN** the library is not copied into the repository and the change records the blocking license

### Requirement: Pool allocator performance
The replacement for the Boost pool allocator SHALL NOT be slower than the Boost version by more than 10 percent on the allocation benchmark in `test/test_perf.cpp`, measured with the same compiler and build type.

#### Scenario: Benchmark comparison
- **WHEN** the allocation benchmark runs against the Boost pool and the replacement, built with the same compiler and build type
- **THEN** the replacement's median time is within 10 percent of the Boost pool's median time, or the difference is recorded with its cause in the change
