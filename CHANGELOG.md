# Changelog

## Unreleased

### Breaking changes

- **Compiler floor raised.** eixx now builds in C++26 mode (`-std=c++26`).
  The minimum compilers are **GCC 14** and **Clang 17**, the first releases
  that accept `-std=c++26`. GCC 13 and Clang 16 are rejected at configure
  time with an error that names the required version.
- **CMake 3.31 or later** is required. Earlier CMake releases do not know
  the C++26 flags for Clang. With CMake 4.x, pass
  `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` until `cmake_minimum_required` is
  raised in `CMakeLists.txt`.

### Changes

- Continuous integration moved from Travis CI to GitHub Actions
  (`.github/workflows/ci.yml`). The matrix is GCC 14, GCC 16, Clang 17, and
  Clang 21. `.travis.yml` was removed.
- Fixed `ERL_NEW_PORT_EXT` encoding for ports. The NEW_PORT_EXT branch was
  unreachable when `ERL_V4_PORT_EXT` was defined, so ports with small ids
  were encoded without a tag. Atoms are encoded as `SMALL_ATOM_UTF8_EXT`
  (119) as OTP 27 does.
- Removed the dynamic exception specifications from `src/server.hpp`
  (ill-formed in C++26).
