# Tasks

## 1. Baseline

- [x] 1.1 Build and run the full test suite on the current C++17 code with the local GCC and record the result in the change; verify the run is green and the log is saved
  - Result: the unchanged code is red (9 failures in `test_eterm`; `baseline-ctest.log`). The host has no Boost, so the build ran in a GCC 14 container with Boost and Erlang headers. After task 1.3 the C++17 suite is green (`post-fix-ctest.log`).
- [x] 1.2 Record the Travis matrix from `.travis.yml` next to the planned GitHub matrix in this change; verify each Travis platform has a GitHub entry or a written reason it does not
- [x] 1.3 Fix the 9 pre-existing `test_eterm` failures on the unchanged C++17 code (atom, port, tuple encoding; see `baseline-ctest.log`) without changing the encoded wire format; verify `test-eixx` passes on GCC 14 in Release and save the log as `post-fix-ctest.log`, keeping `baseline-ctest.log`
  - Result: 6 failures were stale test expectations (atoms encoded as SMALL_ATOM_UTF8_EXT 119 with a 1-byte length, which Erlang 27 emits; one wrong atom name). 1 was a real encoder bug in `port.hxx`: the NEW_PORT_EXT branch was unreachable when ERL_V4_PORT_EXT is defined, so small-id ports were encoded with no tag or integers. The fix makes the NEW_PORT_EXT branch reachable. Erlang 27 decodes the corrected port bytes. The wire format for ports changes from broken to valid. No other encoded output changed.

## 2. Language standard and compiler floor

- [x] 2.1 Change `CMAKE_CXX_STANDARD` to 26 and set `CMAKE_CXX_STANDARD_REQUIRED` in `build-aux/CMakeInit.txt`; verify the compile command shows `-std=c++26` for a sample target
  - Verified: the GCC 14 build uses `-std=gnu++26` and the full suite passes (`cpp26-run2`).
- [x] 2.2 Add the configure-time compiler floor check naming GCC 14 and Clang 17; verify configure fails with GCC 13 and Clang 16 in the matching containers and succeeds with GCC 14 and Clang 17
  - Implemented in `build-aux/CheckCompilerFloor.cmake`, included before `project()` so the version message appears instead of CMake's dialect error. GCC 13 and Clang 16 fail with the version message. GCC 14 configures and builds. Clang 17 passes the compiler check; its later configure stops only because OpenSSL is missing from the test image.
- [x] 2.3 Document the minimum compilers and the C++26 requirement in the README; verify the README build command runs as written with GCC 14
  - Verified in a copy of the repo: `make bootstrap toolchain=gcc build=Release generator=ninja` then `make` succeed with GCC 14 and use `-std=gnu++26`. The README now lists CMake 3.31+, and notes the CMake 4.x `cmake_minimum_required` issue.

## 3. Source changes for C++26

- [x] 3.1 Scan the sources and tests for array comparisons, deprecated variadic comma forms, and dynamic exception specifications (`throw(...)`, 3 hits in `src/server.hpp`, removed in C++17 and ill-formed in C++26), and list each hit in the change; verify the scan command and its output are saved
  - Result: saved in `scan-results.txt`. The 3 `throw(...)` hits in `src/server.hpp` are gone (removed earlier). No variadic-comma hits in compiled code; the 2 `...,` matches are doc comments. The 13 empty `throw()` specifications in `include/` are not the dynamic forms named here. They compile on GCC 14, GCC 16, Clang 17, and Clang 21. Converting them to `noexcept` is a separate follow-up. Array comparisons are not greppable; they were checked by the Clang 21 build with `-Werror=array-compare-cxx26` (task 3.2).
- [x] 3.2 Fix each hit found in 3.1 without changing behavior; verify the full test suite passes on Clang 17 with `-Warray-compare-cxx26` treated as an error
  - Result: no hits to fix. `-Warray-compare-cxx26` does not exist in Clang 17 (added in Clang 20), so the flag check runs on Clang 21 instead, as a decision recorded here: `clang21-scan` built and passed with `-Werror=array-compare-cxx26` (exit 0, 100% tests passed). The Clang 17 suite passes (`clang17-run2`). The CI Clang 21 job also passes the flag.
- [x] 3.3 Build with `-Wc++2c-compat` and fix any new warning in project code; verify the build reports no warnings from `include/` or `src/`
  - Verified on Clang 21 with `-Werror=c++2c-compat`: no hits from `include/` or `src/`. The 20 remaining warnings are pre-existing (`hashtable.hpp` sign-conversion, `tuple.hpp` memset, `test_perf` unused variable).
- [x] 3.4 Replace the generic lambda handlers (`[](auto& ec)`) in the Asio call sites with concrete `boost::system::error_code` parameters, since Boost 1.83 rejects them under C++20 and later; verify the GCC 14 C++26 build and the suite pass
  - Found while applying 2.1: 7 Asio handlers in `basic_otp_connection.hpp`, `transport_otp_connection.hpp`, and `transport_otp_connection_tcp.hxx` (the resolver handler now takes `results_type` and passes `begin()`). Four other generic lambdas are pattern visitors, not Asio handlers, and compile unchanged. Verified in `cpp26-run2`.

## 4. Verification across compilers

- [x] 4.1 Run the full suite with GCC 14 in a container; verify every test passes
  - Result: `cpp26-run2`, 100% passed (1 of 1 test binary). Container `gcc:14` with Boost and Erlang headers.
- [x] 4.2 Run the full suite with Clang 17 in a container; verify every test passes
  - Result: `clang17-run2`, configure, build, and ctest all exit 0.
- [x] 4.3 Run the full suite with the newest local GCC and Clang; verify every test passes and record any warning that comes from Boost headers
  - Result: GCC 16 (`post-fix-gcc16-ctest.log`, `post-fix-gcc16-build.log`): configure, build, and ctest exit 0, 100% passed. Its 9 warnings are all from project files (`test_eterm_refc.cpp` base-class copy constructor, `test_perf.cpp` unused variable) or LTO serial-compilation notes. None come from Boost headers. Clang 21 (`clang21-scan`): exit 0, 100% passed. Its 20 warnings come from project headers, not Boost.

## 5. Continuous integration

- [ ] 5.1 Add the GitHub Actions workflow with the matrix GCC 14, newest GCC, Clang 17, newest Clang; verify the workflow runs green on the branch for all four jobs
  - Written: `.github/workflows/ci.yml`, matrix GCC 14 (`gcc:14`), GCC 16 (`gcc:16`), Clang 17 (`silkeh/clang:17`), and Clang 21 (`silkeh/clang:21`). The images are the ones used for the local runs. Not verified: the workflow has not run on GitHub. Open: push the branch and confirm all four jobs are green. Also confirm that `actions/checkout` runs inside these containers.
- [x] 5.2 Delete `.travis.yml` and remove Travis references from the repository; verify `grep -ri travis` finds nothing outside the change's own records
  - Result: `.travis.yml` deleted (unstaged working-tree deletion). `grep -ril travis` outside `.git`, `openspec/`, and `graphify-out/` finds nothing.
- [x] 5.3 Add release notes listing the breaking compiler floor change; verify the notes state GCC 14, Clang 17, and the GCC 13 and Clang 16 cutoff
  - Result: `CHANGELOG.md` (Unreleased section) states GCC 14, Clang 17, the GCC 13 and Clang 16 cutoff, and the CMake 3.31+ requirement.

## Workflow follow-up

- Archive the change after review.
