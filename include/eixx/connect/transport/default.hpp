//----------------------------------------------------------------------------
/// \file  default.hpp
//----------------------------------------------------------------------------
/// \brief Default transport selection for basic_otp_node.
///
/// `default_transport` is chosen by the build (see the EIXX_TRANSPORT CMake
/// option). Only the selected backend's header is included, so a corosio
/// build does not need Asio and an asio build does not need Corosio.
//----------------------------------------------------------------------------

#pragma once

#if defined(EIXX_TRANSPORT_COROSIO)
#include <eixx/connect/transport/corosio/transport.hpp>
#else
#include <eixx/connect/transport/asio/transport.hpp>
#endif

namespace eixx {

#if defined(EIXX_TRANSPORT_COROSIO)
using default_transport = transport::corosio::backend;
#else
using default_transport = transport::asio::backend;
#endif

namespace connect {

// The default argument is declared here, once, for every header that names
// basic_otp_node.
template <typename Alloc, typename Mutex, typename Transport = default_transport>
class basic_otp_node;

} // namespace connect
} // namespace eixx
