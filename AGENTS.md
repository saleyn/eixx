# AGENTS.md

Guidance for AI coding agents working in this repository.

## Project

eixx is a C++ library for Erlang distribution (the Erlang/OTP node protocol).
It provides the Erlang term model, marshaling, pattern matching, and a node
and mailbox API over a pluggable transport.

- Default branch: `master`.
- Public headers live in `include/eixx/`. Node and transport code is under
  `include/eixx/connect/`.
- Tests live in `test/` (Catch2). `src/` holds `test_node.cpp` and related
  programs.
- Design work is tracked as OpenSpec changes in `openspec/`.

## Build

CMake is the primary build system. A `Makefile` wrapper exists as well.

```sh
cmake -S . -B build -G Ninja -DTOOLCHAIN=gcc -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build
ctest --test-dir build --output-on-failure
```

- `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` is needed with CMake 4.x.
- `TOOLCHAIN=gcc|clang` selects the compiler in the top-level CMakeLists. It
  and `CMAKE_BUILD_TYPE` are required.
- `EIXX_TRANSPORT=asio` (default) or `corosio` (opt-in) selects the transport
  backend. Build and test both when touching transport code.
- Use `make -j` with a job cap of half the machine's cores, not unbounded
  `-j`.

## Tests

- `test-eterm` (registered as `test-eixx` in ctest), `test-perf`,
  `test-connect`, `test-lockfree`, and `test-corosio` (corosio only) are the
  ctest targets.
- Run the ctest suite before reporting a change as done. Say so plainly if a
  test cannot run in your environment.
- For memory errors, ASan/UBSan builds are used. Pin
  `-DALIGNOF_UINT64_T=8` for sanitizer builds, because an instrumented probe
  otherwise yields 1.

### Test Quality Rules
- NEVER edit or weaken an existing assertion to make a suite pass.
- NEVER delete a test because it is failing.
- Fix the source code, not the test.

## Code style

- C and C++ code uses 2 spaces per indent level.
- Single-statement `if`, `else`, `for`, and `while` bodies have no braces.
- `*` and `&` attach to the type: `char* p`, `int& r`.
- Use functional-style casts only for single-identifier types: `int(x)`.
  Leave `static_cast` and the other named casts alone.
- Section delimiters are `//` followed by dashes out to 80 columns. Comments
  wrap at 80 columns.
- Prefer `//` comments over `/* ... */`, unless the comment appears in the
  middle of a statement (e.g. `test(/* intentionally unused */ int) {...}`) or
  in the header's copyright block.
- Member naming:
  - A class or struct that declares a constructor uses `m_` for non-static
    members, keeps them private, and gets a getter and setter.
  - A class or struct with no constructor keeps its member names, with no
    prefix and no accessors.
  - Static members use `s_`.
  - Global constants use `CS_` (upper snake case). Other globals use `g_`.
- Do not reindent lines you are not otherwise changing.

### Keep Project Structure
Do not move files around unless authorized by the user.

### License Header
When you create a new C++ file by hand, start it with the contents of
`src/.license-header`, then for header files the `#pragma once` clause. Replace
the `<...>` markers with required details. Do not copy a header from another
file, because the template is the source of truth.

### Comment Width
Wrap C++ comments at 80 columns, counting the leading `//` or `/*` or `*/` or
indentation. This applies to doc comments and to comments inside functions. Do
not wrap:
- the license header, which keeps its template layout.

## Git

- Commit only when asked. Do not push unless asked.
- Commit messages must not contain `Co-Authored-By: Claude` trailers.
- Do not commit `.claude/`, `graphify-out/`, or any file that may hold
  secrets.

## Specs

- Use the `openspec` CLI for change proposals, `validate`, and `archive`.
  Do not hand-create files under `openspec/changes/`.
