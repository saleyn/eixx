//----------------------------------------------------------------------------
/// \file  uds_config.hpp
//----------------------------------------------------------------------------
/// \brief Whether the build includes Unix domain socket (UDS) transport.
///
/// CMake sets EIXX_HAS_UDS. Without it, the default is 1 on every platform
/// except Windows, which has no POSIX sockets. When EIXX_HAS_UDS is 0, the UDS
/// stream, the UDS connection and the uds:// node names are left out.
//----------------------------------------------------------------------------

#pragma once

#ifndef EIXX_HAS_UDS
#  if defined(_WIN32)
#    define EIXX_HAS_UDS 0
#  else
#    define EIXX_HAS_UDS 1
#  endif
#endif
