//----------------------------------------------------------------------------
/// \file  transport.hpp
//----------------------------------------------------------------------------
/// \brief The `asio` transport backend.
///
/// Adapters over standalone Asio sockets, acceptor, and timer that satisfy the
/// transport concept in `eixx/connect/transport/concept.hpp`. The adapters
/// take the callback arguments as `std::error_code`, and take buffers as
/// `std::span`. The TCP connection layer uses these adapters for its I/O;
/// the resolver and socket options still use Asio directly.
//----------------------------------------------------------------------------

#pragma once

#include <chrono>
#include <cstddef>
#include <deque>
#include <span>
#include <string>
#include <vector>
#include <system_error>
#include <type_traits>
#include <utility>
#include <unistd.h>
#include <asio.hpp>
#include <eixx/connect/transport/concept.hpp>
#include <eixx/util/error.hpp>
#include <eixx/connect/transport/uds_config.hpp>

namespace eixx::transport::asio {

//----------------------------------------------------------------------------
// Error code conversion is util::to_std_error in eixx/util/error.hpp.
//----------------------------------------------------------------------------


//----------------------------------------------------------------------------
// Stream over any standalone Asio stream protocol (TCP or local).
//----------------------------------------------------------------------------
template <typename Protocol>
class stream_adapter {
public:
  using endpoint = typename Protocol::endpoint;
  using socket_type = typename Protocol::socket;

  explicit stream_adapter(::asio::io_context& a_svc)
  : m_socket(a_svc)
  {}

  /// Wrap a socket that was already connected or accepted.
  explicit stream_adapter(socket_type&& a_socket)
  : m_socket(std::move(a_socket))
  {}

  template <typename Handler>
  void async_connect(const endpoint& a_ep, Handler&& a_h)
  {
    m_socket.async_connect(a_ep,
                           [h = std::decay_t<Handler>(std::forward<Handler>(a_h))]
                           (const std::error_code& a_ec) mutable {
                             h(util::to_std_error(a_ec));
                           });
  }

  /// Awaitable form. Failures are thrown as std::system_error.
  ::asio::awaitable<void> connect_co(const endpoint& a_ep)
  {
    co_await m_socket.async_connect(a_ep, ::asio::use_awaitable);
  }

  /// Awaitable form. Returns the number of bytes read.
  ::asio::awaitable<std::size_t> read_some_co(std::span<std::byte> a_buf)
  {
    co_return co_await m_socket.async_read_some(
      ::asio::buffer(a_buf.data(), a_buf.size()), ::asio::use_awaitable);
  }

  /// Awaitable form. Returns the number of bytes written.
  ::asio::awaitable<std::size_t> write_some_co(std::span<const std::byte> a_buf)
  {
    co_return co_await m_socket.async_write_some(
      ::asio::buffer(a_buf.data(), a_buf.size()), ::asio::use_awaitable);
  }

  template <typename Handler>
  void async_read_some(std::span<std::byte> a_buf, Handler&& a_h)
  {
    m_socket.async_read_some(::asio::buffer(a_buf.data(), a_buf.size()),
                             [h = std::decay_t<Handler>(std::forward<Handler>(a_h))]
                             (const std::error_code& a_ec, std::size_t a_n) mutable {
                               h(util::to_std_error(a_ec), a_n);
                             });
  }

  template <typename Handler>
  void async_write_some(std::span<const std::byte> a_buf, Handler&& a_h)
  {
    m_socket.async_write_some(::asio::buffer(a_buf.data(), a_buf.size()),
                              [h = std::decay_t<Handler>(std::forward<Handler>(a_h))]
                              (const std::error_code& a_ec, std::size_t a_n) mutable {
                                h(util::to_std_error(a_ec), a_n);
                              });
  }

  void close()
  {
    std::error_code l_ec;
    m_socket.close(l_ec);
  }

  //--- Socket state (socket_ops concept).

  void close(std::error_code& a_ec) { m_socket.close(a_ec); }

  void set_non_blocking(bool a_on, std::error_code& a_ec)
  {
    m_socket.non_blocking(a_on, a_ec);
  }

  int native_handle() { return m_socket.native_handle(); }

  endpoint remote_endpoint(std::error_code& a_ec)
  {
    return m_socket.remote_endpoint(a_ec);
  }

  //--- TCP options (tcp_options concept). Only valid for TCP streams.

  void set_no_delay(bool a_on, std::error_code& a_ec)
  {
    m_socket.set_option(::asio::ip::tcp::no_delay(a_on), a_ec);
  }

  void set_keep_alive(bool a_on, std::error_code& a_ec)
  {
    m_socket.set_option(::asio::socket_base::keep_alive(a_on), a_ec);
  }

  /// Endpoint for a socket path. Only meaningful for local streams.
  static endpoint from_path(const std::string& a_path)
  {
    return endpoint(a_path);
  }

  /// Executor the socket runs on, for spawning work that uses it.
  auto executor() { return m_socket.get_executor(); }

  /// Awaitable: writes every byte of a_buf. Returns the number written.
  /// Failures are thrown as std::system_error.
  ::asio::awaitable<std::size_t> write_all_co(std::span<const std::byte> a_buf)
  {
    co_return co_await ::asio::async_write(m_socket,
                                           ::asio::buffer(a_buf.data(), a_buf.size()), ::asio::use_awaitable);
  }

  /// Awaitable: writes every span in a_bufs, in order. The spans must stay
  /// valid until the write completes.
  ::asio::awaitable<std::size_t>
  write_all_co(std::deque<std::span<const std::byte>> a_bufs)
  {
    std::vector<::asio::const_buffer> l_bufs;
    l_bufs.reserve(a_bufs.size());
    for (const auto& l_b : a_bufs)
    l_bufs.emplace_back(l_b.data(), l_b.size());
    co_return co_await ::asio::async_write(m_socket, l_bufs, ::asio::use_awaitable);
  }

  /// Awaitable: reads until at least a_min bytes are stored in a_buf.
  /// Returns the number read. Failures are thrown as std::system_error.
  ::asio::awaitable<std::size_t> read_at_least_co(std::span<std::byte> a_buf,
                                                  std::size_t a_min)
  {
    co_return co_await ::asio::async_read(m_socket,
                                          ::asio::buffer(a_buf.data(), a_buf.size()),
                                          ::asio::transfer_at_least(a_min), ::asio::use_awaitable);
  }

private:
  socket_type m_socket;
};

//----------------------------------------------------------------------------
// TCP name resolution (resolver concept).
//----------------------------------------------------------------------------
class resolver_adapter {
public:
  using endpoint = ::asio::ip::tcp::endpoint;

  explicit resolver_adapter(::asio::io_context& a_svc)
  : m_resolver(a_svc)
  {}

  template <typename Handler>
  void async_resolve(const std::string& a_host, const std::string& a_svc,
                     Handler&& a_h)
  {
    m_resolver.async_resolve(a_host, a_svc,
                             [h = std::decay_t<Handler>(std::forward<Handler>(a_h))]
                             (const std::error_code& a_ec,
                              ::asio::ip::tcp::resolver::results_type a_res) mutable {
                               std::vector<endpoint> l_eps;
                               if (!a_ec)
                                 l_eps.assign(a_res.begin(), a_res.end());
                               h(util::to_std_error(a_ec), std::move(l_eps));
                             });
  }

  /// Awaitable form. Failures are thrown as std::system_error.
  ::asio::awaitable<std::vector<endpoint>>
  resolve_co(const std::string& a_host, const std::string& a_svc)
  {
    auto l_res = co_await m_resolver.async_resolve(a_host, a_svc,
                                                   ::asio::use_awaitable);
    co_return std::vector<endpoint>(l_res.begin(), l_res.end());
  }

private:
  ::asio::ip::tcp::resolver m_resolver;
};

//----------------------------------------------------------------------------
// TCP acceptor. The concept's accept takes no socket, so the adapter accepts
// into an internal socket, which the caller takes with take_accepted().
//----------------------------------------------------------------------------
class acceptor_adapter {
public:
  using endpoint = ::asio::ip::tcp::endpoint;

  acceptor_adapter(::asio::io_context& a_svc, const endpoint& a_ep)
  : m_acceptor(a_svc, a_ep)
  , m_pending(a_svc)
  {}

  template <typename Handler>
  void async_accept(Handler&& a_h)
  {
    m_acceptor.async_accept(m_pending,
                            [h = std::decay_t<Handler>(std::forward<Handler>(a_h))]
                            (const std::error_code& a_ec) mutable {
                              h(util::to_std_error(a_ec));
                            });
  }

  /// Awaitable form of async_accept. Failures are thrown as std::system_error.
  ::asio::awaitable<void> accept_co()
  {
    co_await m_acceptor.async_accept(m_pending, ::asio::use_awaitable);
  }

  /// The socket filled by the last successful async_accept.
  stream_adapter<::asio::ip::tcp> take_accepted()
  {
    return stream_adapter<::asio::ip::tcp>(std::move(m_pending));
  }

  endpoint local_endpoint() const { return m_acceptor.local_endpoint(); }

  void close()
  {
    std::error_code l_ec;
    m_acceptor.close(l_ec);
  }

private:
  ::asio::ip::tcp::acceptor m_acceptor;
  ::asio::ip::tcp::socket   m_pending;
};

#if EIXX_HAS_UDS
//----------------------------------------------------------------------------
// Unix domain acceptor. Binds to a socket path, removing a stale socket file
// first. The accepted connection is kept until take_accepted().
//----------------------------------------------------------------------------
class uds_acceptor {
public:
  uds_acceptor(::asio::io_context& a_svc, const std::string& a_path)
  : m_acceptor(a_svc, prepare(a_path))
  , m_pending(a_svc)
  {}

  template <typename Handler>
  void async_accept(Handler&& a_h)
  {
    m_acceptor.async_accept(m_pending,
                            [h = std::decay_t<Handler>(std::forward<Handler>(a_h))]
                            (const std::error_code& a_ec) mutable {
                              h(util::to_std_error(a_ec));
                            });
  }

  /// Awaitable form of async_accept. Failures are thrown as std::system_error.
  ::asio::awaitable<void> accept_co()
  {
    co_await m_acceptor.async_accept(m_pending, ::asio::use_awaitable);
  }

  /// The socket filled by the last successful accept.
  stream_adapter<::asio::local::stream_protocol> take_accepted()
  {
    return stream_adapter<::asio::local::stream_protocol>(std::move(m_pending));
  }

  void close()
  {
    std::error_code l_ec;
    m_acceptor.close(l_ec);
  }

private:
  /// Removes a stale socket file, which would make the bind fail.
  static ::asio::local::stream_protocol::endpoint
  prepare(const std::string& a_path)
  {
    ::unlink(a_path.c_str());
    return ::asio::local::stream_protocol::endpoint(a_path);
  }

  ::asio::local::stream_protocol::acceptor m_acceptor;
  ::asio::local::stream_protocol::socket   m_pending;
};
#endif // EIXX_HAS_UDS

//----------------------------------------------------------------------------
// Timer.
//----------------------------------------------------------------------------
class timer_adapter {
public:
  explicit timer_adapter(::asio::io_context& a_svc)
  : m_timer(a_svc)
  {}

  void expires_after(std::chrono::milliseconds a_d)
  {
    m_timer.expires_after(a_d);
  }

  template <typename Handler>
  void async_wait(Handler&& a_h)
  {
    m_timer.async_wait(
      [h = std::decay_t<Handler>(std::forward<Handler>(a_h))]
      (const std::error_code& a_ec) mutable {
        h(util::to_std_error(a_ec));
      });
  }

  /// Returns the number of waits that were stopped.
  std::size_t cancel()
  {
    return m_timer.cancel();
  }

  /// Awaitable form of async_wait. Cancellation is thrown as std::system_error.
  ::asio::awaitable<void> wait_co()
  {
    co_await m_timer.async_wait(::asio::use_awaitable);
  }

private:
  ::asio::steady_timer m_timer;
};

//----------------------------------------------------------------------------
// The backend. Satisfies transport::transport.
//----------------------------------------------------------------------------
struct backend {
  using tcp_stream   = stream_adapter<::asio::ip::tcp>;
  using tcp_acceptor = acceptor_adapter;
  using tcp_resolver = resolver_adapter;
#if EIXX_HAS_UDS
  using uds_stream   = stream_adapter<::asio::local::stream_protocol>;
  using uds_acceptor = ::eixx::transport::asio::uds_acceptor;
#endif
  using timer        = timer_adapter;
};

} // namespace eixx::transport::asio
