# Spec Delta

## Purpose

Defines the language standard eixx is built with, the compiler versions that must build it, and the continuous integration that checks both on every change.

## ADDED Requirements

### Requirement: C++26 language standard
The build SHALL compile all eixx library, test, and tool sources in the C++26 language mode (`-std=c++26`), and SHALL NOT fall back to an earlier standard when the requested one is unavailable.

#### Scenario: Default configuration uses C++26
- **WHEN** the project is configured with default options on a supported compiler
- **THEN** every translation unit is compiled with the C++26 language mode

#### Scenario: Unsupported compiler fails configuration
- **WHEN** the project is configured with a compiler that does not accept `-std=c++26`
- **THEN** configuration fails with a message stating the minimum supported compiler versions

### Requirement: Minimum compiler versions
eixx SHALL support GCC 14 or later and Clang 17 or later. Builds with GCC 13 or earlier, or Clang 16 or earlier, are not supported.

#### Scenario: Minimum GCC builds
- **WHEN** the test suite is built with GCC 14
- **THEN** the build and every test that passed before the change still pass

#### Scenario: Minimum Clang builds
- **WHEN** the test suite is built with Clang 17
- **THEN** the build and every test that passed before the change still pass

#### Scenario: Older compiler rejected
- **WHEN** the test suite is built with GCC 13 or Clang 16
- **THEN** configuration fails and the error names GCC 14 and Clang 17 as the minimum versions

### Requirement: Continuous integration on GitHub Actions
Continuous integration SHALL run on GitHub Actions, and the Travis CI configuration SHALL be removed from the repository. Every change to the default branch SHALL build and run the test suite on the minimum supported compilers and on the newest available release of each compiler.

#### Scenario: Travis configuration removed
- **WHEN** the repository is inspected after the change
- **THEN** no `.travis.yml` file exists and no Travis configuration is referenced from the build or documentation

#### Scenario: CI matrix runs on pull requests
- **WHEN** a pull request is opened or updated
- **THEN** GitHub Actions builds and runs the test suite for GCC 14, the newest GCC, Clang 17, and the newest Clang

#### Scenario: Failing configuration blocks merge
- **WHEN** a matrix job fails to build or any test fails
- **THEN** the job is reported as failed on the pull request
