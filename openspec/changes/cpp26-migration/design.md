# Design

## Context

The build sets the language standard in `build-aux/CMakeInit.txt`, currently
C++17, and adds warning flags in the top-level `CMakeLists.txt`. Continuous
integration is a Travis configuration (`.travis.yml`) that builds with GCC 10.
See proposal.md for motivation and specs/build-toolchain/spec.md for the
required behavior.

## Goals / Non-Goals

**Goals:**
- Build every target in the C++26 language mode.
- Set the minimum compiler versions from evidence, not guesses.
- Run the test suite in CI on the minimum and newest compilers.

**Non-Goals:**
- Using new C++26 library or language features. This change moves the mode, not
  the code's feature usage. Adopting features is separate work.
- Removing Boost. That is `remove-boost-dependency`.
- Changing the transport layer. That is `transport-abstraction-corosio`.

## Decisions

**D1. The minimum compilers are the first releases that accept `-std=c++26`.**
Checked by compiling an empty translation unit with each release in a container:
GCC 13 rejects the flag and GCC 14 accepts it (GCC 14.4.0 tested). Clang 16 and
15 reject it, and Clang 17, 18, 19, 20, 21, and 23 accept it. The floor is GCC
14 and Clang 17. Acceptance of the flag does not mean every C++26 feature is
implemented. GCC's own status page marks C++26 support as experimental before
GCC 16, and this change does not depend on any feature beyond the mode.

**D2. Set the standard in one place.** `CMAKE_CXX_STANDARD` is changed from 17 to
26 in `build-aux/CMakeInit.txt`, and `CMAKE_CXX_STANDARD_REQUIRED` is set so
CMake does not quietly fall back to an earlier standard. Extensions stay at
CMake's default, so existing GNU-extension code keeps compiling; turning them
off is a separate cleanup.

**D3. Floor check at configure time.** CMake checks the compiler version when
configuring and stops with a message naming GCC 14 and Clang 17. The check runs
before any compile, so the error is clear instead of a flag error or a template
failure later.

**D4. CI on GitHub Actions with a fixed matrix.** One workflow builds and tests
on GCC 14, the newest GCC, Clang 17, and the newest Clang, on Linux. Dependencies
come from the runner's package manager and the Boost packages still required
until `remove-boost-dependency` lands. Travis is removed in the same change so
there is one CI system during the transition.

**D5. Fix code that C++26 changes, guided by warnings.** Known C++26 removals and
changes that need source updates:
- Array comparison (`==`, `<`) on arrays is removed (P2865R6). Clang 20 and later
  warn with `-Warray-compare-cxx26`, enabled as an error by default.
- Deprecated variadic comma forms (P3176R1) are ill-formed in some positions.
The source is scanned with `-Wc++2c-compat` and the affected lines fixed. No
behavior changes are allowed.

## Risks / Trade-offs

- **GCC 14 implements C++26 as experimental** → Pin the minimum to the tested
  version and run the matrix on the newest GCC too, so breakage shows early.
- **Boost headers may warn or fail in C++26 mode** → Test against the Boost
  versions shipped with the CI runner, and record any warning that comes from
  Boost in the change instead of silencing it globally.
- **Users on GCC 13 or Clang 16 lose support** → Breaking change, stated in
  proposal.md and the release notes. No fallback mode is kept.
- **The removal of Travis could drop a platform Travis covered** → Compare the
  Travis matrix with the GitHub matrix before deleting the file.

## Migration Plan

1. Record the current build and test results on C++17 as the baseline.
2. Change the standard and add the configure-time floor check.
3. Fix the warnings and errors the C++26 mode produces, one compiler at a time.
4. Add the GitHub Actions workflow and remove `.travis.yml` once the workflow is
   green on the branch.

Rollback: set the standard back to 17 and restore `.travis.yml`. No runtime
data or wire format changes.

## Open Questions

None. Each choice above is either confirmed by a test or is a reversible build
setting.
