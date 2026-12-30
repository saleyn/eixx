# vim:ts=2:sw=2:et
cmake_minimum_required(VERSION 3.1.0 FATAL_ERROR)

# Overrides - must be placed before 'project'
set(CMAKE_USER_MAKE_RULES_OVERRIDE "${CMAKE_SOURCE_DIR}/build-aux/CMakeInit.txt")

# Compiler floor for C++26 - must run before 'project' (see the script header)
include(${CMAKE_SOURCE_DIR}/build-aux/CheckCompilerFloor.cmake)

project(eixx VERSION 1.5)

#===============================================================================
# CMAKE options customization
#===============================================================================
option(VERBOSE                 "Turn verbosity on|off"                      OFF)
option(EIXX_MARSHAL_ONLY       "Limit build to eterm marshal lib on|off"    OFF)
set(EIXX_TRANSPORT "asio" CACHE STRING "Transport backend: asio or corosio")
set_property(CACHE EIXX_TRANSPORT PROPERTY STRINGS asio corosio)
if(NOT EIXX_TRANSPORT STREQUAL "asio" AND NOT EIXX_TRANSPORT STREQUAL "corosio")
  message(FATAL_ERROR
    "EIXX_TRANSPORT must be 'asio' or 'corosio', got '${EIXX_TRANSPORT}'")
endif()

# UDS transport needs POSIX sockets. Where there are none (Windows), UDS is
# left out of the build and configure still succeeds. EIXX_SIMULATE_NON_POSIX=ON
# takes that path on any host, so it can be tested on Linux.
option(EIXX_SIMULATE_NON_POSIX "Test hook: build as a non-POSIX platform (no UDS)" OFF)
if(EIXX_SIMULATE_NON_POSIX OR NOT UNIX)
  set(EIXX_HAS_UDS 0)
else()
  set(EIXX_HAS_UDS 1)
endif()
message(STATUS "UDS transport: ${EIXX_HAS_UDS}")
add_definitions(-DEIXX_HAS_UDS=${EIXX_HAS_UDS})
if(EIXX_TRANSPORT STREQUAL "corosio")
  add_definitions(-DEIXX_TRANSPORT_COROSIO=1)
endif()

# Standalone Asio for the asio transport. The minimum version is the first
# release with use_awaitable.hpp, awaitable.hpp, and co_spawn.hpp (1.13.0;
# 1.12.x lacks them).
if(EIXX_TRANSPORT STREQUAL "asio")
  set(EIXX_ASIO_TAG "asio-1-36-0" CACHE STRING "Standalone Asio tag fetched for the asio transport")
  set(EIXX_ASIO_MIN_VERSION 101300)
  include(FetchContent)
  # Standalone Asio has no CMake project, so it is populated, not made available.
  if(POLICY CMP0169)
    cmake_policy(SET CMP0169 OLD)
  endif()
  FetchContent_Declare(asio
    GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
    GIT_TAG        ${EIXX_ASIO_TAG}
    GIT_SHALLOW    TRUE)
  FetchContent_GetProperties(asio)
  if(NOT asio_POPULATED)
    FetchContent_Populate(asio)
  endif()
  set(EIXX_ASIO_INCLUDE_DIR "${asio_SOURCE_DIR}/asio/include")
  file(STRINGS "${EIXX_ASIO_INCLUDE_DIR}/asio/version.hpp" _eixx_asio_ver
       REGEX "^#define ASIO_VERSION [0-9]+")
  string(REGEX REPLACE "^#define ASIO_VERSION ([0-9]+).*" "\\1" _eixx_asio_ver "${_eixx_asio_ver}")
  if(_eixx_asio_ver LESS EIXX_ASIO_MIN_VERSION)
    message(FATAL_ERROR
      "Standalone Asio ${EIXX_ASIO_TAG} (ASIO_VERSION ${_eixx_asio_ver}) is older than the "
      "minimum ${EIXX_ASIO_MIN_VERSION} required for use_awaitable")
  endif()
  message(STATUS "Using standalone Asio ${EIXX_ASIO_TAG} (ASIO_VERSION ${_eixx_asio_ver})")
  include_directories(SYSTEM ${EIXX_ASIO_INCLUDE_DIR})
endif()

# Corosio and Capy for the corosio transport. Both are fetched at pinned
# commits, since neither has release tags. Capy is added first because Corosio
# links to Boost::capy. Their tests, examples, and benchmarks are not built.
# Neither library needs Boost or standalone Asio.
if(EIXX_TRANSPORT STREQUAL "corosio")
  set(EIXX_CAPY_TAG "3add27b11667097506c2fcdccf983136282a8bc2"
      CACHE STRING "Capy commit fetched for the corosio transport")
  set(EIXX_COROSIO_TAG "cb2445182ce848bc436d6a47a49758a47899af1d"
      CACHE STRING "Corosio commit fetched for the corosio transport")
  include(FetchContent)
  FetchContent_Declare(capy
    GIT_REPOSITORY https://github.com/cppalliance/capy.git
    GIT_TAG        ${EIXX_CAPY_TAG}
    GIT_SHALLOW    TRUE)
  FetchContent_Declare(corosio
    GIT_REPOSITORY https://github.com/cppalliance/corosio.git
    GIT_TAG        ${EIXX_COROSIO_TAG}
    GIT_SHALLOW    TRUE)
  set(BOOST_CAPY_BUILD_TESTS OFF)
  set(BOOST_CAPY_BUILD_EXAMPLES OFF)
  set(BOOST_COROSIO_BUILD_TESTS OFF)
  set(BOOST_COROSIO_BUILD_BENCH OFF)
  set(BOOST_COROSIO_BUILD_EXAMPLES OFF)
  FetchContent_MakeAvailable(capy corosio)
  message(STATUS "Using Corosio ${EIXX_COROSIO_TAG} and Capy ${EIXX_CAPY_TAG}")
endif()

if(VERBOSE)
  set(CMAKE_VERBOSE_MAKEFILE ON)
endif()
if(WITH_ENUM_SERIALIZATION)
  set(UTXX_ENUM_SUPPORT_SERIALIZATION ON)
endif()

string(TOLOWER ${TOOLCHAIN} toolchain)
string(TOLOWER "${CMAKE_BUILD_TYPE}" CMAKE_BUILD_TYPE)

# Custom extensions
include(${CMAKE_CURRENT_SOURCE_DIR}/build-aux/CMakeEx.txt)

#-------------------------------------------------------------------------------
# Toolchain
#-------------------------------------------------------------------------------
# See also build/CMakeInit.txt
if("${toolchain}" STREQUAL "gcc")
  if(NOT CMAKE_C_COMPILER)
    set(CMAKE_C_COMPILER   "gcc")
  endif()
  if(NOT CMAKE_CXX_COMPILER)
    set(CMAKE_CXX_COMPILER "g++")
  endif()
  add_definitions(-fopenmp -Wall -Wextra -Wpedantic -Wshadow -Wno-strict-aliasing -Wconversion -Wsign-conversion)

  if("${CMAKE_BUILD_TYPE}" STREQUAL "release")
    add_definitions(-flto -funroll-loops -fomit-frame-pointer)

    # The following will omit all symbol information from the build:
    #add_definitions(-Wl,-s)
    #set(CMAKE_EXE_LINKER_FLAGS  "${CMAKE_EXE_LINKER_FLAGS} -s")
  endif()
elseif("${toolchain}" STREQUAL "intel")
  set(CMAKE_C_COMPILER   "icc")
  set(CMAKE_CXX_COMPILER "icpc")
  add_definitions(-openmp)

elseif("${toolchain}" STREQUAL "clang")
  if(NOT CMAKE_C_COMPILER)
    set(CMAKE_C_COMPILER   "clang")
  endif()
  if(NOT CMAKE_CXX_COMPILER)
    set(CMAKE_CXX_COMPILER "clang++")
  endif()
  add_definitions(-Wall -Wextra -Wpedantic -Wshadow -Wno-strict-aliasing -Wconversion -Wsign-conversion)
else()
  message(FATAL_ERROR "Invalid toolchain: ${TOOLCHAIN}")
endif()

# Append "_d" to the library when doing debug build
if (CMAKE_BUILD_TYPE STREQUAL "debug")
  set(LIB_SUFFIX "_d")
endif()

# Note: explicit c++14 definitions done in CMakeInit.txt.
# Alternative is to set for each target:
# target_compile_features(${PROJECT_NAME} PRIVATE cxx_lambda_init_captures)

add_definitions(
	-D_REENTRANT
	-Wno-unused-local-typedefs
  -Wno-deprecated-declarations
  -Wpedantic
)

message(STATUS "Configuring for the "
               "${BoldMagenta}${TOOLCHAIN}${ClrReset} toolchain "
               "${BoldMagenta}${CMAKE_BUILD_TYPE}${ClrReset} build")

#-------------------------------------------------------------------------------
# Policies
#-------------------------------------------------------------------------------

# RPATH configuration
# ===================
# Don't skip the full RPATH for the build tree
set(CMAKE_SKIP_BUILD_RPATH  FALSE)
# When building, don't use the install RPATH already
# (but later on when installing)
set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
set(CMAKE_INSTALL_RPATH "${CMAKE_BINARY_DIR}/src:${CMAKE_INSTALL_PREFIX}/lib")
# Add the automatically determined parts of the RPATH
# which point to directories outside the build tree to the install RPATH
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)

#-------------------------------------------------------------------------------
# Custom cmake libs
#-------------------------------------------------------------------------------
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} ${CMAKE_CURRENT_SOURCE_DIR}/build-aux)

#include(${CMAKE_ROOT}/Modules/CheckTypeSize.cmake)
#include(${CMAKE_ROOT}/Modules/CheckFunctionExists.cmake)
#include(${CMAKE_ROOT}/Modules/CheckStructHasMember.cmake)
include(${CMAKE_ROOT}/Modules/CheckIncludeFile.cmake)
include(${CMAKE_SOURCE_DIR}/build-aux/AlignOf.cmake)
#include(${CMAKE_SOURCE_DIR}/build-aux/FindErlang.cmake)

#-------------------------------------------------------------------------------
# Dependent packages and their directory locations
#-------------------------------------------------------------------------------
find_package(PkgConfig)
find_package(OpenSSL REQUIRED)
find_package(Erlang  REQUIRED)

set(PKG_ROOT_DIR "/opt/pkg" CACHE STRING "Package root directory")

set(CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/build")

#-------------------------------------------------------------------------------
# Platform-specific checks
#-------------------------------------------------------------------------------
set(CMAKE_REQUIRED_INCLUDES ${ERLANG_EI_PATH}/src)
CHECK_INCLUDE_FILE(epmd/ei_epmd.h HAVE_EI_EPMD)
unset(CMAKE_REQUIRED_INCLUDES)
ALIGNOF(uint64_t cpp UINT64_T)

#-------------------------------------------------------------------------------
# MAKE options
#-------------------------------------------------------------------------------

include_directories(
  SYSTEM
  ${OPENSSL_INCLUDE_DIR}
  ${Erlang_EI_INCLUDE_DIR}
  ${Erlang_EI_DIR}/src
)
include_directories(
  ${CMAKE_SOURCE_DIR}/include
  ${CMAKE_BINARY_DIR}/include
)
include_directories(
  SYSTEM
  ${CMAKE_SOURCE_DIR}/third_party
)
link_directories(
  ${Erlang_EI_LIBRARY_DIR}
)

set(EIXX_LIBS
  ${Erlang_EI_LIBRARIES}
  ${OPENSSL_LIBRARIES}  # For MD5 support
  pthread
)
# The corosio transport's headers are used by the library and every test.
if(EIXX_TRANSPORT STREQUAL "corosio")
  list(APPEND EIXX_LIBS Boost::corosio Boost::capy)
endif()

#-------------------------------------------------------------------------------
# Configure files
#-------------------------------------------------------------------------------
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/config.h.in"
               "${CMAKE_CURRENT_BINARY_DIR}/include/${PROJECT_NAME}/config.h"
 							 @ONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/${PROJECT_NAME}.pc.in"
               "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.pc" @ONLY)
#-------------------------------------------------------------------------------
# Srcs and Targets:
#-------------------------------------------------------------------------------

add_subdirectory(${CMAKE_SOURCE_DIR}/src)
add_subdirectory(${CMAKE_SOURCE_DIR}/test)

#===============================================================================
# Installation
#===============================================================================
install(
  DIRECTORY   ${CMAKE_SOURCE_DIR}/include/${PROJECT_NAME}
  DESTINATION ${CMAKE_INSTALL_PREFIX}/include
  FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp" PATTERN "*.hxx"
)
# Vendored header (with its license) that the installed headers include
install(
  DIRECTORY   ${CMAKE_SOURCE_DIR}/third_party/concurrentqueue
  DESTINATION ${CMAKE_INSTALL_PREFIX}/include
)
install(
  FILES       ${CMAKE_CURRENT_BINARY_DIR}/include/${PROJECT_NAME}/config.h
  DESTINATION ${CMAKE_INSTALL_PREFIX}/include/${PROJECT_NAME}
)
install(
	FILES 		  ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.pc
  DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/pkgconfig
)
install(
	FILES 		  ${CMAKE_SOURCE_DIR}/LICENSE
						  ${CMAKE_SOURCE_DIR}/README.md
	DESTINATION ${CMAKE_INSTALL_PREFIX}/share 
)

#===============================================================================
# Uninstallation
# Prereq: copy the uninstall.cmake file to the appropriate CMAKE_MODULE_PATH.
#===============================================================================
set_directory_properties(
  PROPERTIES ADDITIONAL_MAKE_CLEAN_FILES "${AddCleanFiles}"
)

#add_custom_target(
#  uninstall "${CMAKE_COMMAND}" -P "${CMAKE_MODULE_PATH}/uninstall.cmake"
#)

#===============================================================================
# CTEST options
#===============================================================================
enable_testing()

add_test(test-eixx test/test-eterm)
add_test(test-perf test/test-perf -i 1000)
if(NOT EIXX_MARSHAL_ONLY)
  add_test(test-connect test/test-connect)
  add_test(test-lockfree test/test-lockfree)
endif()
if(EIXX_TRANSPORT STREQUAL "corosio")
  add_test(test-corosio test/test-corosio)
endif()

#===============================================================================
# Documentation options
#===============================================================================
# add a target to generate API documentation with Doxygen
find_package(Doxygen)
if(DOXYGEN_FOUND)
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/build-aux/Doxyfile.in
                 ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
                 @ONLY)
  add_custom_target(doc
    ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    COMMENT "${ClrBold}Generating API documentation with Doxygen${ClrReset}"
    VERBATIM
  )
endif()

# Post-install script (installation of symlinks):
install(SCRIPT ${CMAKE_SOURCE_DIR}/build-aux/install-symlinks.cmake)
