# CI matrix: Travis (current) vs GitHub Actions (planned)

Recorded for task 1.2. Source of the Travis column: `.travis.yml` on master.

| Aspect | Travis (current) | GitHub Actions (planned) | Reason for difference |
|---|---|---|---|
| OS | Linux, `dist: bionic` (Ubuntu 18.04) | Linux, current `ubuntu-latest` | bionic cannot provide GCC 14 or Clang 17 from its own repositories |
| Compiler | GCC 10 (`gcc-10`/`g++-10`) | GCC 14, newest GCC, Clang 17, newest Clang | GCC 10 is below the new floor (GCC 14+) |
| Build type | Debug (`make bootstrap build=Debug`) | Debug, and Release for the newest compilers | Release is the configuration that showed the baseline failures; both are needed |
| Erlang | OTP 23.0 | Erlang/OTP from the runner's package manager | OTP 23 is not packaged for current runners; the build only needs `erl_interface` headers (`ei.h`) |
| Boost | 1.74 from PPA (`libboost-latest`) | Boost from the runner's package manager until `remove-boost-dependency` lands | Boost is removed by that change; the matrix must follow it |
| Build driver | `make bootstrap`, `make`, `make install` | CMake directly, Ninja | The Makefile wrapper is not needed in CI |
| `make test` | Yes | Yes, per matrix job | Kept |
| `make doc` (doxygen) | Yes | Not in the matrix | Documentation build is not a compiler-floor concern; kept as a separate optional job, to be decided in task 5.1 |
| `make install` | Yes | Not in the matrix | Install is not verified by the existing tests; out of scope for this change |

## Coverage check

- Travis platform: Linux, GCC 10, Debug, Boost 1.74, OTP 23, `make test`.
  - Covered: Linux (all jobs), Debug (GCC 14 and Clang 17 jobs), `make test` (all jobs).
  - Not covered by design: GCC 10 (below the floor), Boost 1.74 (removed by a later change), OTP 23 (not packaged on current runners).
- Documentation and install steps are not part of the matrix; the reason is recorded above.
