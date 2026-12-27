//----------------------------------------------------------------------------
/// \file  host_lookup.hpp
//----------------------------------------------------------------------------
/// \brief Host name check that does not depend on a transport backend.
//----------------------------------------------------------------------------

#pragma once

#include <string>
#if defined(_WIN32)
#  include <ws2tcpip.h>
#else
#  include <netdb.h>
#  include <unistd.h>
#endif

namespace eixx {
namespace util {

//----------------------------------------------------------------------------
/// True when \a a_host is a numeric IP address literal (no lookup is done).
//----------------------------------------------------------------------------
inline bool is_ip_literal(const std::string& a_host)
{
  addrinfo l_hints{};
  l_hints.ai_family = AF_UNSPEC;
  l_hints.ai_flags  = AI_NUMERICHOST;
  addrinfo* l_res = nullptr;
  if (::getaddrinfo(a_host.c_str(), nullptr, &l_hints, &l_res) != 0)
    return false;
  ::freeaddrinfo(l_res);
  return true;
}

//----------------------------------------------------------------------------
/// The machine's host name, or an empty string if it cannot be read.
//----------------------------------------------------------------------------
inline std::string local_host_name()
{
  char l_buf[256] = {};
  if (::gethostname(l_buf, sizeof(l_buf) - 1) != 0)
    return std::string();
  return std::string(l_buf);
}

//----------------------------------------------------------------------------
/// Returns true when \a a_host resolves to at least one address. The lookup
/// blocks, so it is for node-name setup, not for the event loop.
//----------------------------------------------------------------------------
inline bool host_resolves(const std::string& a_host)
{
  addrinfo l_hints{};
  l_hints.ai_family = AF_UNSPEC;
  addrinfo* l_res = nullptr;
  if (::getaddrinfo(a_host.c_str(), nullptr, &l_hints, &l_res) != 0)
    return false;
  ::freeaddrinfo(l_res);
  return true;
}

} // namespace util
} // namespace eixx
