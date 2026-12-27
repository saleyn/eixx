# Proposal

## Why

C++26 does not add networking or the other library facilities eixx takes from
Boost, so the Boost dependency cannot be removed by changing the language
standard alone. Boost is used for Asio, the Boost.Test suite, error codes,
smart pointers, threads, pool allocators, a lock-free queue, a property tree,
endian helpers, and a few smaller pieces. Most of these have standard
equivalents in C++26. A few do not, and need a decision on what replaces them.

## What Changes

- Remove every Boost header and library from the library, tools, and tests.
  Replace each use with the standard library, with an in-tree implementation,
  or with a named third-party library where neither exists.
- **BREAKING**: public signatures that expose Boost types change to the
  standard equivalent: `boost::system::error_code` becomes `std::error_code`,
  `boost::function` becomes `std::function`, and `boost::shared_ptr` becomes
  `std::shared_ptr`.
- Replace the Boost.Test suite with Catch2, fetched by CMake at a pinned version.
- Use standalone Asio, not Boost.Asio, for the `asio` transport backend defined
  in `transport-abstraction-corosio`.
- Replace the pool allocators and the property-tree configuration with the
  replacements listed in design.md.
- Replace the Boost lock-free queue with `moodycamel::ConcurrentQueue`, vendored
  under `third_party/concurrentqueue/` at a pinned commit.
- Depends on `cpp26-migration`, which sets the language mode and floor that these
  replacements are written against. The Asio part also depends on
  `transport-abstraction-corosio` task 3.2.

## Capabilities

### New Capabilities
- `build-dependencies`: the required and optional third-party libraries eixx
  builds against, the rule that Boost is not one of them, and the test framework.

### Modified Capabilities
<!-- None. No existing specs under openspec/specs/. -->

## Impact

- **Code**: every file that includes `boost/` (about 40 includes across
  `include/eixx/`, `src/`, and `test/`), plus `src/server.hpp`, which is the
  property-tree user.
- **Build**: `CMakeLists.txt`, `src/CMakeLists.txt`, `test/CMakeLists.txt`, and
  the Boost find-package logic.
- **Tests**: every test file that uses `BOOST_AUTO_TEST_CASE` or `BOOST_CHECK*`.
- **Users**: callers who pass Boost types across eixx's public API must switch to
  the standard types. This is the main compatibility cost.
