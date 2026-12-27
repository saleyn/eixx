//----------------------------------------------------------------------------
/// \file  transport.hpp
//----------------------------------------------------------------------------
/// \brief The `corosio` transport backend: TCP stream, acceptor, and timer.
///
/// Adapters over Corosio sockets and timers with the callback interface of
/// the transport concept in `eixx/connect/transport/concept.hpp`. Each
/// operation runs as a Capy task on the io_context's executor and calls the
/// handler when it completes. Errors are passed as `std::error_code`.
///
/// The UDS stream and acceptor use Corosio's local stream sockets (D5 in the
/// transport-abstraction-corosio design). Everything in this header refers to Corosio and Capy by their `::boost`
/// names, because the eixx namespace `eixx::transport::corosio` shadows them.
//----------------------------------------------------------------------------

#pragma once

#include <chrono>
#include <cstddef>
#include <span>
#include <deque>
#include <string>
#include <stop_token>
#include <vector>
#include <system_error>
#include <type_traits>
#include <utility>
#include <eixx/connect/transport/uds_config.hpp>
#include <boost/corosio/delay.hpp>
#include <boost/corosio/endpoint.hpp>
#include <boost/corosio/resolver.hpp>
#include <boost/corosio/socket_option.hpp>
#include <boost/corosio/io_context.hpp>
#if EIXX_HAS_UDS
#include <boost/corosio/local_endpoint.hpp>
#include <boost/corosio/local_stream_acceptor.hpp>
#include <boost/corosio/local_stream_socket.hpp>
#endif
#include <boost/corosio/tcp_acceptor.hpp>
#include <boost/corosio/tcp_socket.hpp>
#include <boost/capy/buffers.hpp>
#include <boost/capy/ex/run_async.hpp>
#include <boost/capy/io/write.hpp>
#include <boost/capy/task.hpp>

namespace eixx::transport::corosio {

//----------------------------------------------------------------------------
// Operations. Each one is a task that awaits a Corosio operation and then
// calls the handler with the result.
//----------------------------------------------------------------------------
namespace detail {

template <typename Socket, typename Endpoint, typename Handler>
::boost::capy::task<>
connect_op(Socket& a_sock, Endpoint a_ep, Handler a_h)
{
  auto [l_ec] = co_await a_sock.connect(a_ep);
  a_h(l_ec);
}

template <typename Socket, typename Handler>
::boost::capy::task<>
read_op(Socket& a_sock, std::span<std::byte> a_buf, Handler a_h)
{
  auto [l_ec, l_n] = co_await a_sock.read_some(
    ::boost::capy::mutable_buffer(a_buf.data(), a_buf.size()));
  a_h(l_ec, l_n);
}

template <typename Socket, typename Handler>
::boost::capy::task<>
write_op(Socket& a_sock, std::span<const std::byte> a_buf, Handler a_h)
{
  auto [l_ec, l_n] = co_await a_sock.write_some(
    ::boost::capy::const_buffer(a_buf.data(), a_buf.size()));
  a_h(l_ec, l_n);
}

template <typename Acceptor, typename Socket, typename Handler>
::boost::capy::task<>
accept_op(Acceptor& a_acc, Socket& a_peer, Handler a_h)
{
  auto [l_ec] = co_await a_acc.accept(a_peer);
  a_h(l_ec);
}

template <typename Handler>
::boost::capy::task<>
wait_op(std::chrono::nanoseconds a_dur, Handler a_h)
{
  auto [l_ec] = co_await ::boost::corosio::delay(a_dur);
  a_h(l_ec);
}

template <typename Handler>
::boost::capy::task<>
resolve_op(::boost::corosio::resolver& a_res, std::string a_host,
           std::string a_svc, Handler a_h)
{
  auto [l_ec, l_eps] = co_await a_res.resolve(a_host, a_svc);
  a_h(l_ec, std::move(l_eps));
}

template <typename Socket, typename Endpoint>
::boost::capy::task<>
connect_co(Socket& a_sock, Endpoint a_ep)
{
  auto [l_ec] = co_await a_sock.connect(a_ep);
  if (l_ec)
  throw std::system_error(l_ec, "connect");
}

template <typename Socket>
::boost::capy::task<std::size_t>
read_at_least(Socket& a_sock, std::span<std::byte> a_buf, std::size_t a_min)
{
  std::size_t l_total = 0;
  while (l_total < a_min) {
    auto [l_ec, l_n] = co_await a_sock.read_some(
      ::boost::capy::mutable_buffer(a_buf.data() + l_total,
                                    a_buf.size() - l_total));
    if (l_ec)
    throw std::system_error(l_ec, "read");
    l_total += l_n;
  }
  co_return l_total;
}

template <typename Socket>
::boost::capy::task<std::size_t>
write_all(Socket& a_sock, std::span<const std::byte> a_buf)
{
  std::size_t l_total = 0;
  while (l_total < a_buf.size()) {
    auto [l_ec, l_n] = co_await a_sock.write_some(
      ::boost::capy::const_buffer(a_buf.data() + l_total,
                                  a_buf.size() - l_total));
    if (l_ec)
    throw std::system_error(l_ec, "write");
    l_total += l_n;
  }
  co_return l_total;
}

template <typename Socket>
::boost::capy::task<std::size_t>
write_all_list(Socket& a_sock, std::deque<std::span<const std::byte>> a_bufs)
{
  std::size_t l_total = 0;
  for (const auto& l_b : a_bufs)
  l_total += co_await write_all(a_sock, l_b);
  co_return l_total;
}

template <typename Task>
void spawn(::boost::corosio::io_context& a_ctx, Task&& a_task)
{
  ::boost::capy::run_async(a_ctx.get_executor())(std::forward<Task>(a_task));
}

} // namespace detail

//----------------------------------------------------------------------------
/// TCP stream over a Corosio socket.
//----------------------------------------------------------------------------
class tcp_stream {
public:
  using endpoint = ::boost::corosio::endpoint;

  explicit tcp_stream(::boost::corosio::io_context& a_ctx)
  : m_ctx(a_ctx)
  , m_socket(a_ctx)
  {}

  /// Wrap a socket that was already accepted.
  tcp_stream(::boost::corosio::io_context& a_ctx,
             ::boost::corosio::tcp_socket&& a_socket)
  : m_ctx(a_ctx)
  , m_socket(std::move(a_socket))
  {}

  template <typename Handler>
  void async_connect(const endpoint& a_ep, Handler&& a_h)
  {
    detail::spawn(m_ctx, detail::connect_op(m_socket, a_ep,
                                            std::decay_t<Handler>(std::forward<Handler>(a_h))));
  }

  template <typename Handler>
  void async_read_some(std::span<std::byte> a_buf, Handler&& a_h)
  {
    detail::spawn(m_ctx, detail::read_op(m_socket, a_buf,
                                         std::decay_t<Handler>(std::forward<Handler>(a_h))));
  }

  template <typename Handler>
  void async_write_some(std::span<const std::byte> a_buf, Handler&& a_h)
  {
    detail::spawn(m_ctx, detail::write_op(m_socket, a_buf,
                                          std::decay_t<Handler>(std::forward<Handler>(a_h))));
  }

  //--- Awaitable forms. Failures are thrown as std::system_error.

  ::boost::capy::task<> connect_co(const endpoint& a_ep)
  {
    return detail::connect_co(m_socket, a_ep);
  }

  /// Reads until at least a_min bytes are stored in a_buf. Returns the number
  /// read.
  ::boost::capy::task<std::size_t> read_at_least_co(std::span<std::byte> a_buf,
                                                    std::size_t a_min)
  {
    return detail::read_at_least(m_socket, a_buf, a_min);
  }

  /// Writes every byte of a_buf. Returns the number written.
  ::boost::capy::task<std::size_t> write_all_co(std::span<const std::byte> a_buf)
  {
    return detail::write_all(m_socket, a_buf);
  }

  /// Writes every span in a_bufs, in order. The spans must stay valid until
  /// the write completes.
  ::boost::capy::task<std::size_t>
  write_all_co(std::deque<std::span<const std::byte>> a_bufs)
  {
    return detail::write_all_list(m_socket, std::move(a_bufs));
  }

  void close() { m_socket.close(); }

  //--- Socket state (socket_ops concept).

  void close(std::error_code& a_ec) { m_socket.close(); a_ec = {}; }

  /// Corosio sockets are always non-blocking, so this does nothing.
  void set_non_blocking(bool, std::error_code& a_ec) { a_ec = {}; }

  int native_handle() { return static_cast<int>(m_socket.native_handle()); }

  endpoint remote_endpoint(std::error_code& a_ec)
  {
    a_ec = {};
    return m_socket.remote_endpoint();
  }

  //--- TCP options (tcp_options concept).

  void set_no_delay(bool a_on, std::error_code& a_ec)
  {
    a_ec = m_socket.set_option(::boost::corosio::socket_option::no_delay(a_on));
  }

  void set_keep_alive(bool a_on, std::error_code& a_ec)
  {
    a_ec = m_socket.set_option(::boost::corosio::socket_option::keep_alive(a_on));
  }

private:
  ::boost::corosio::io_context& m_ctx;
  ::boost::corosio::tcp_socket  m_socket;
};

//----------------------------------------------------------------------------
/// TCP name resolution over a Corosio resolver.
//----------------------------------------------------------------------------
class tcp_resolver {
public:
  using endpoint = ::boost::corosio::endpoint;

  explicit tcp_resolver(::boost::corosio::io_context& a_ctx)
  : m_ctx(a_ctx)
  , m_res(a_ctx)
  {}

  template <typename Handler>
  void async_resolve(const std::string& a_host, const std::string& a_svc,
                     Handler&& a_h)
  {
    detail::spawn(m_ctx, detail::resolve_op(m_res, a_host, a_svc,
                                            std::decay_t<Handler>(std::forward<Handler>(a_h))));
  }

  /// Resolves host and service. Failures are thrown as std::system_error.
  ::boost::capy::task<std::vector<endpoint>>
  resolve_co(const std::string& a_host, const std::string& a_svc)
  {
    auto [l_ec, l_eps] = co_await m_res.resolve(a_host, a_svc);
    if (l_ec)
    throw std::system_error(l_ec, "resolve");
    co_return std::vector<endpoint>(l_eps.begin(), l_eps.end());
  }

private:
  ::boost::corosio::io_context& m_ctx;
  ::boost::corosio::resolver    m_res;
};

//----------------------------------------------------------------------------
/// TCP acceptor. The accepted connection is kept until take_accepted().
//----------------------------------------------------------------------------
class tcp_acceptor {
public:
  tcp_acceptor(::boost::corosio::io_context& a_ctx,
               ::boost::corosio::endpoint a_ep)
  : m_ctx(a_ctx)
  , m_acc(a_ctx, a_ep)
  , m_accepted(a_ctx)
  {}

  template <typename Handler>
  void async_accept(Handler&& a_h)
  {
    detail::spawn(m_ctx, detail::accept_op(m_acc, m_accepted,
                                           std::decay_t<Handler>(std::forward<Handler>(a_h))));
  }

  /// Moves the connection accepted by the last async_accept() into a stream.
  tcp_stream take_accepted()
  {
    return tcp_stream(m_ctx, std::move(m_accepted));
  }

  ::boost::corosio::endpoint local_endpoint() const
  {
    return m_acc.local_endpoint();
  }

  void close() { m_acc.close(); }

private:
  ::boost::corosio::io_context&  m_ctx;
  ::boost::corosio::tcp_acceptor m_acc;
  ::boost::corosio::tcp_socket   m_accepted;
};

#if EIXX_HAS_UDS
//----------------------------------------------------------------------------
/// Unix domain stream socket over a Corosio local stream socket.
//----------------------------------------------------------------------------
class uds_stream {
public:
  using endpoint = ::boost::corosio::local_endpoint;

  explicit uds_stream(::boost::corosio::io_context& a_ctx)
  : m_ctx(a_ctx)
  , m_socket(a_ctx)
  {}

  /// Wrap a socket that was already accepted.
  uds_stream(::boost::corosio::io_context& a_ctx,
             ::boost::corosio::local_stream_socket&& a_socket)
  : m_ctx(a_ctx)
  , m_socket(std::move(a_socket))
  {}

  template <typename Handler>
  void async_connect(const endpoint& a_ep, Handler&& a_h)
  {
    detail::spawn(m_ctx, detail::connect_op(m_socket, a_ep,
                                            std::decay_t<Handler>(std::forward<Handler>(a_h))));
  }

  template <typename Handler>
  void async_read_some(std::span<std::byte> a_buf, Handler&& a_h)
  {
    detail::spawn(m_ctx, detail::read_op(m_socket, a_buf,
                                         std::decay_t<Handler>(std::forward<Handler>(a_h))));
  }

  template <typename Handler>
  void async_write_some(std::span<const std::byte> a_buf, Handler&& a_h)
  {
    detail::spawn(m_ctx, detail::write_op(m_socket, a_buf,
                                          std::decay_t<Handler>(std::forward<Handler>(a_h))));
  }

  //--- Awaitable forms. Failures are thrown as std::system_error.

  ::boost::capy::task<> connect_co(const endpoint& a_ep)
  {
    return detail::connect_co(m_socket, a_ep);
  }

  /// Reads until at least a_min bytes are stored in a_buf. Returns the number
  /// read.
  ::boost::capy::task<std::size_t> read_at_least_co(std::span<std::byte> a_buf,
                                                    std::size_t a_min)
  {
    return detail::read_at_least(m_socket, a_buf, a_min);
  }

  /// Writes every byte of a_buf. Returns the number written.
  ::boost::capy::task<std::size_t> write_all_co(std::span<const std::byte> a_buf)
  {
    return detail::write_all(m_socket, a_buf);
  }

  /// Writes every span in a_bufs, in order. The spans must stay valid until
  /// the write completes.
  ::boost::capy::task<std::size_t>
  write_all_co(std::deque<std::span<const std::byte>> a_bufs)
  {
    return detail::write_all_list(m_socket, std::move(a_bufs));
  }

  /// Endpoint for a socket path. Throws std::system_error if the path is
  /// not valid.
  static endpoint from_path(const std::string& a_path)
  {
    auto [l_ec, l_ep] = ::boost::corosio::make_local_endpoint(a_path);
    if (l_ec)
    throw std::system_error(l_ec, "uds endpoint");
    return l_ep;
  }

  void close() { m_socket.close(); }

  //--- Socket state (socket_ops concept).

  void close(std::error_code& a_ec) { m_socket.close(); a_ec = {}; }

  /// Corosio sockets are always non-blocking, so this does nothing.
  void set_non_blocking(bool, std::error_code& a_ec) { a_ec = {}; }

  int native_handle() { return static_cast<int>(m_socket.native_handle()); }

  ::boost::corosio::local_endpoint remote_endpoint(std::error_code& a_ec)
  {
    a_ec = {};
    return m_socket.remote_endpoint();
  }

private:
  ::boost::corosio::io_context&        m_ctx;
  ::boost::corosio::local_stream_socket m_socket;
};

//----------------------------------------------------------------------------
/// Unix domain acceptor. Binds to a socket path, removing a stale socket file
/// first. The accepted connection is kept until take_accepted().
//----------------------------------------------------------------------------
class uds_acceptor {
public:
  uds_acceptor(::boost::corosio::io_context& a_ctx,
               const std::string& a_path)
  : m_ctx(a_ctx)
  , m_acc(a_ctx)
  , m_accepted(a_ctx)
  {
    auto [l_lec, l_ep] = ::boost::corosio::make_local_endpoint(a_path);
    if (l_lec)
    throw std::system_error(l_lec, "uds endpoint");
    if (auto l_ec = m_acc.open())
    throw std::system_error(l_ec, "uds open");
    if (auto l_ec = m_acc.bind(l_ep,
                               ::boost::corosio::bind_option::unlink_existing))
    throw std::system_error(l_ec, "uds bind");
    if (auto l_ec = m_acc.listen())
    throw std::system_error(l_ec, "uds listen");
  }

  template <typename Handler>
  void async_accept(Handler&& a_h)
  {
    detail::spawn(m_ctx, detail::accept_op(m_acc, m_accepted,
                                           std::decay_t<Handler>(std::forward<Handler>(a_h))));
  }

  /// Awaitable form of async_accept. Failures are thrown as std::system_error.
  ::boost::capy::task<> accept_co()
  {
    auto [l_ec] = co_await m_acc.accept(m_accepted);
    if (l_ec)
    throw std::system_error(l_ec, "uds accept");
  }

  /// Moves the connection accepted by the last async_accept() into a stream.
  uds_stream take_accepted()
  {
    return uds_stream(m_ctx, std::move(m_accepted));
  }

  void close() { m_acc.close(); }

private:
  ::boost::corosio::io_context&          m_ctx;
  ::boost::corosio::local_stream_acceptor m_acc;
  ::boost::corosio::local_stream_socket  m_accepted;
};

#endif // EIXX_HAS_UDS

//----------------------------------------------------------------------------
/// One-shot timer. async_wait() waits for the duration set by expires_after().
/// cancel() stops the most recent wait, which then reports an error.
//----------------------------------------------------------------------------
class timer {
public:
  explicit timer(::boost::corosio::io_context& a_ctx)
  : m_ctx(a_ctx)
  {}

  template <typename Rep, typename Period>
  void expires_after(std::chrono::duration<Rep, Period> a_dur)
  {
    // A wait can mean "forever", as milliseconds::max() does in async_queue.
    // Cap it, so the conversion to nanoseconds cannot overflow.
    constexpr auto l_cap = std::chrono::hours(24 * 365 * 100);
    if (a_dur > l_cap)
    a_dur = l_cap;
    m_dur = std::chrono::duration_cast<std::chrono::nanoseconds>(a_dur);
  }

  template <typename Handler>
  void async_wait(Handler&& a_h)
  {
    m_stop = std::stop_source();
    ::boost::capy::run_async(m_ctx.get_executor(), m_stop.get_token())(
      detail::wait_op(m_dur, std::decay_t<Handler>(std::forward<Handler>(a_h))));
  }

  /// Returns the number of waits that were stopped (0 or 1).
  std::size_t cancel()
  {
    if (!m_stop.stop_possible() || m_stop.stop_requested())
    return 0;
    m_stop.request_stop();
    return 1;
  }

private:
  ::boost::corosio::io_context& m_ctx;
  std::chrono::nanoseconds      m_dur{0};
  std::stop_source              m_stop;
};

//----------------------------------------------------------------------------
/// The backend, with the same member types as the asio backend, so it
/// satisfies `eixx::transport::transport`.
//----------------------------------------------------------------------------
struct backend {
  using tcp_stream   = ::eixx::transport::corosio::tcp_stream;
  using tcp_acceptor = ::eixx::transport::corosio::tcp_acceptor;
  using tcp_resolver = ::eixx::transport::corosio::tcp_resolver;
#if EIXX_HAS_UDS
  using uds_stream   = ::eixx::transport::corosio::uds_stream;
  using uds_acceptor = ::eixx::transport::corosio::uds_acceptor;
#endif
  using timer        = ::eixx::transport::corosio::timer;
};

} // namespace eixx::transport::corosio
