//----------------------------------------------------------------------------
/// \file  concept.hpp
//----------------------------------------------------------------------------
/// \brief Transport concept used by the connection layer.
///
/// A transport is a type with four nested types: `tcp_stream`, `tcp_acceptor`,
/// `uds_stream`, and `timer`. Each one provides the operations the connection
/// layer needs. Every asynchronous operation takes a completion handler, and
/// the handler is called with a `std::error_code` (plus a byte count for reads
/// and writes). The connection layer refers only to this concept, not to any
/// backend's types.
//----------------------------------------------------------------------------

#pragma once

#include <chrono>
#include <concepts>
#include <cstddef>
#include <span>
#include <string>
#include <system_error>
#include <vector>
#include <eixx/connect/transport/uds_config.hpp>

namespace eixx::transport {

//----------------------------------------------------------------------------
// Byte views over raw buffers, for the stream operations.
//----------------------------------------------------------------------------
inline std::span<std::byte> bytes_of(void* a_p, std::size_t a_n)
{
  return {static_cast<std::byte*>(a_p), a_n};
}

inline std::span<const std::byte> bytes_of(const void* a_p, std::size_t a_n)
{
  return {static_cast<const std::byte*>(a_p), a_n};
}

//----------------------------------------------------------------------------
// Stream operations: connect, read, write, close.
//----------------------------------------------------------------------------
template <typename S>
concept stream =
  requires(S& s, const typename S::endpoint& ep,
           std::span<std::byte> rbuf, std::span<const std::byte> wbuf) {
    typename S::endpoint;
    s.async_connect(ep, [](std::error_code) {});
    s.async_read_some(rbuf, [](std::error_code, std::size_t) {});
    s.async_write_some(wbuf, [](std::error_code, std::size_t) {});
    s.close();
  };

//----------------------------------------------------------------------------
// Acceptor operations: accept, close.
//----------------------------------------------------------------------------
template <typename A>
concept acceptor =
  requires(A& a) {
    a.async_accept([](std::error_code) {});
    a.close();
  };

//----------------------------------------------------------------------------
// Socket state, for both TCP and UDS streams: close, blocking mode, native
// handle, and the remote endpoint. Errors are reported through the error_code.
//----------------------------------------------------------------------------
template <typename S>
concept socket_ops =
  requires(S& s, bool a_on, std::error_code& a_ec) {
    s.close(a_ec);
    s.set_non_blocking(a_on, a_ec);
    s.native_handle();
    s.remote_endpoint(a_ec);
  };

//----------------------------------------------------------------------------
// TCP socket options. A UDS stream does not have these.
//----------------------------------------------------------------------------
template <typename S>
concept tcp_options =
  requires(S& s, bool a_on, std::error_code& a_ec) {
    s.set_no_delay(a_on, a_ec);
    s.set_keep_alive(a_on, a_ec);
  };

//----------------------------------------------------------------------------
// TCP name resolution: resolve a host and service to endpoints. The handler
// gets the error code and the endpoints found.
//----------------------------------------------------------------------------
template <typename R>
concept resolver =
  requires(R& r, const std::string& a_host, const std::string& a_svc) {
    typename R::endpoint;
    r.async_resolve(a_host, a_svc,
                    [](std::error_code, std::vector<typename R::endpoint>) {});
  };

//----------------------------------------------------------------------------
// Timer operations: set expiry, wait, cancel.
//----------------------------------------------------------------------------
template <typename T>
concept timer =
  requires(T& t) {
    t.expires_after(std::chrono::milliseconds(1));
    t.async_wait([](std::error_code) {});
    t.cancel();
  };

//----------------------------------------------------------------------------
// A complete transport backend.
//----------------------------------------------------------------------------
template <typename T>
concept transport =
  requires {
    typename T::tcp_stream;
    typename T::tcp_acceptor;
    typename T::tcp_resolver;
    typename T::timer;
  }
  && stream<typename T::tcp_stream>
  && socket_ops<typename T::tcp_stream>
  && tcp_options<typename T::tcp_stream>
  && resolver<typename T::tcp_resolver>
#if EIXX_HAS_UDS
  && requires { typename T::uds_stream; }
  && stream<typename T::uds_stream>
  && socket_ops<typename T::uds_stream>
#endif
  && acceptor<typename T::tcp_acceptor>
  && timer<typename T::timer>;

} // namespace eixx::transport
