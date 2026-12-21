# Proposal

## Why

eixx is built as C++17 with a Travis CI configuration pinned to GCC 10. The
planned networking rewrite (see `transport-abstraction-corosio`) needs
coroutines and a newer language baseline, and the toolchain floor has to rise
before that work can start. Travis is also a CI service the project no longer
wants to depend on.

## What Changes

- Raise the language standard from C++17 to C++26 in the CMake build
  (`build-aux/CMakeInit.txt`).
- **BREAKING**: raise the minimum supported compilers to GCC 14+ and Clang 17+,
  the first releases that accept `-std=c++26` (GCC 13 rejects it, Clang 16
  rejects it). Builds with GCC 13 or older, or Clang 16 or older, are no longer
  supported.
- Remove the Travis CI configuration (`.travis.yml`) and replace it with GitHub
  Actions workflows that build and test on the supported compiler floor and on
  current releases.
- Update code that does not compile under C++26 or under the new compiler floor,
  without changing runtime behavior.

## Capabilities

### New Capabilities
- `build-toolchain`: the language standard, supported compiler versions, and the
  CI matrix that verifies them.

### Modified Capabilities
<!-- None. No existing specs under openspec/specs/. -->

## Impact

- **Build**: `build-aux/CMakeInit.txt`, `CMakeLists.txt`, `src/CMakeLists.txt`,
  `test/CMakeLists.txt`.
- **CI**: `.travis.yml` removed; new `.github/workflows/` files added.
- **Code**: any source that relies on C++17-only behavior that C++26 changes or
  removes. The extent is not known until the compile is attempted with the new
  standard.
- **Users**: anyone building with GCC 13 or older, or Clang 16 or older, must
  upgrade their toolchain.
