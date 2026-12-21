# vim:ts=2:sw=2:et
#-------------------------------------------------------------------------------
# Compiler floor check for the C++26 language mode.
#
# Runs before project() so the error names the required versions. Without this,
# CMake's own dialect check fails first with a message that does not mention
# the minimum compilers.
#
# The compiler is probed from CMAKE_CXX_COMPILER (if given), else $CXX, else c++.
#-------------------------------------------------------------------------------

if(CMAKE_CXX_COMPILER)
  set(_eixx_cxx "${CMAKE_CXX_COMPILER}")
elseif(DEFINED ENV{CXX})
  set(_eixx_cxx "$ENV{CXX}")
else()
  set(_eixx_cxx "c++")
endif()

execute_process(
  COMMAND ${_eixx_cxx} --version
  OUTPUT_VARIABLE _eixx_cxx_version_text
  ERROR_QUIET
  RESULT_VARIABLE _eixx_cxx_probe_rc)

if(NOT _eixx_cxx_probe_rc EQUAL 0)
  message(WARNING "eixx: could not run '${_eixx_cxx} --version'; skipping compiler floor check")
elseif(_eixx_cxx_version_text MATCHES "clang version ([0-9]+)")
  set(_eixx_major "${CMAKE_MATCH_1}")
  if(_eixx_major LESS 17)
    message(FATAL_ERROR
      "eixx requires Clang 17 or later (C++26). Found Clang ${_eixx_major}.")
  endif()
else()
  execute_process(
    COMMAND ${_eixx_cxx} -dumpfullversion
    OUTPUT_VARIABLE _eixx_gcc_version
    ERROR_QUIET
    OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(_eixx_gcc_version MATCHES "^([0-9]+)")
    set(_eixx_major "${CMAKE_MATCH_1}")
    if(_eixx_major LESS 14)
      message(FATAL_ERROR
        "eixx requires GCC 14 or later (C++26). Found GCC ${_eixx_gcc_version}.")
    endif()
  endif()
endif()
