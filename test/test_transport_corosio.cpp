//----------------------------------------------------------------------------
/// \file  test_transport_corosio.cpp
//----------------------------------------------------------------------------
/// \brief Checks the `corosio` transport adapters: TCP and UDS
///        connect-and-exchange, and the timer. Built only with
///        EIXX_TRANSPORT=corosio.
//----------------------------------------------------------------------------

#include <catch2/catch_test_macros.hpp>
#include <eixx/connect/transport/concept.hpp>
#include <eixx/connect/transport/corosio/transport.hpp>
#include <cstddef>
#include <cstdint>
#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <unistd.h>

namespace corosio = ::boost::corosio;
namespace tc      = eixx::transport::corosio;

// The full transport concept: TCP stream, TCP acceptor, UDS stream, timer.
static_assert(eixx::transport::transport<tc::backend>);
static_assert(eixx::transport::stream<tc::tcp_stream>);
#if EIXX_HAS_UDS
static_assert(eixx::transport::stream<tc::uds_stream>);
#endif
static_assert(eixx::transport::acceptor<tc::tcp_acceptor>);
static_assert(eixx::transport::resolver<tc::tcp_resolver>);
static_assert(eixx::transport::socket_ops<tc::tcp_stream>);
static_assert(eixx::transport::tcp_options<tc::tcp_stream>);
static_assert(eixx::transport::timer<tc::timer>);

namespace {

//----------------------------------------------------------------------------
// Client sends msg, the server reads it and writes it back, and the client
// reads the echo. Works for any stream and acceptor that follow the concept.
//----------------------------------------------------------------------------
template <typename Acceptor, typename Stream, typename Endpoint>
void run_exchange(corosio::io_context& a_ctx, Acceptor& a_acc,
                  Endpoint a_ep, const std::string& a_msg,
                  std::string& a_received, std::string& a_echoed,
                  std::error_code& a_err)
{
  std::array<std::byte, 128> l_sbuf{};
  std::array<std::byte, 128> l_cbuf{};
  std::error_code l_accept_ec, l_connect_ec;

  auto l_client = std::make_shared<Stream>(a_ctx);
  std::shared_ptr<Stream> l_server;
  std::function<void()> l_server_read, l_client_read;

  l_server_read = [&]() {
    l_server->async_read_some(l_sbuf,
                              [&](std::error_code l_ec, std::size_t l_n) {
                                if (l_ec) {
                                  a_err = l_ec;
                                  return;
                                }
                                a_received.append(reinterpret_cast<const char*>(l_sbuf.data()), l_n);
                                l_server->async_write_some(
                                  std::span<const std::byte>(l_sbuf.data(), l_n),
                                  [&](std::error_code, std::size_t) {
                                    if (a_received.size() < a_msg.size())
                                    l_server_read();
                                  });
                              });
  };

  l_client_read = [&]() {
    l_client->async_read_some(l_cbuf,
                              [&](std::error_code l_ec, std::size_t l_n) {
                                if (l_ec) {
                                  a_err = l_ec;
                                  return;
                                }
                                a_echoed.append(reinterpret_cast<const char*>(l_cbuf.data()), l_n);
                                if (a_echoed.size() < a_msg.size())
                                l_client_read();
                              });
  };

  a_acc.async_accept([&](std::error_code l_ec) {
    l_accept_ec = l_ec;
    if (l_ec)
    return;
    l_server = std::make_shared<Stream>(a_acc.take_accepted());
    l_server_read();
  });

  l_client->async_connect(a_ep, [&](std::error_code l_ec) {
    l_connect_ec = l_ec;
    if (l_ec)
    return;
    l_client->async_write_some(
      std::span<const std::byte>(
        reinterpret_cast<const std::byte*>(a_msg.data()), a_msg.size()),
      [&](std::error_code, std::size_t) { l_client_read(); });
  });

  a_ctx.run();

  if (l_accept_ec)
  a_err = l_accept_ec;
  if (l_connect_ec)
  a_err = l_connect_ec;
}

std::string make_msg()
{
  std::string l_msg;
  for (std::size_t i = 0; i < 64; ++i)
  l_msg.push_back(static_cast<char>('a' + (i % 26)));
  return l_msg;
}

} // namespace

TEST_CASE("test_corosio_tcp_exchange")
{
  corosio::io_context ctx;
  tc::tcp_acceptor acc(ctx,
                       corosio::endpoint(corosio::ipv4_address::loopback(), 0));
  const std::uint16_t port = acc.local_endpoint().port();
  REQUIRE(port != 0);

  std::string received, echoed;
  std::error_code err;
  const std::string msg = make_msg();
  run_exchange<tc::tcp_acceptor, tc::tcp_stream>(ctx, acc,
                                                 corosio::endpoint(corosio::ipv4_address::loopback(), port), msg,
                                                 received, echoed, err);

  INFO("error: " << err.message());
  REQUIRE(!err);
  REQUIRE(received == msg);
  REQUIRE(echoed == msg);
}

#if EIXX_HAS_UDS
TEST_CASE("test_corosio_uds_exchange")
{
  // Short path: sun_path is limited to about 108 bytes.
  const std::filesystem::path l_path =
  std::filesystem::temp_directory_path() /
  ("eixx-corosio-" + std::to_string(::getpid()) + ".sock");
  std::filesystem::remove(l_path);

  corosio::io_context ctx;
  tc::uds_acceptor acc(ctx, l_path.string());

  std::string received, echoed;
  std::error_code err;
  const std::string msg = make_msg();
  auto [l_ec, l_ep] = corosio::make_local_endpoint(l_path.string());
  REQUIRE(!l_ec);
  run_exchange<tc::uds_acceptor, tc::uds_stream>(ctx, acc, l_ep, msg,
                                                 received, echoed, err);

  acc.close();
  std::filesystem::remove(l_path);

  INFO("error: " << err.message());
  REQUIRE(!err);
  REQUIRE(received == msg);
  REQUIRE(echoed == msg);
}

#endif // EIXX_HAS_UDS

TEST_CASE("test_corosio_timer_fires")
{
  corosio::io_context ctx;
  tc::timer t(ctx);
  std::error_code ec{std::make_error_code(std::errc::invalid_argument)};
  bool fired = false;

  t.expires_after(std::chrono::milliseconds(10));
  t.async_wait([&](std::error_code a_ec) {
    ec = a_ec;
    fired = true;
  });
  ctx.run();

  REQUIRE(fired);
  REQUIRE(!ec);
}

TEST_CASE("test_corosio_timer_cancel")
{
  corosio::io_context ctx;
  tc::timer t(ctx);
  std::error_code ec;
  bool fired = false;

  t.expires_after(std::chrono::seconds(30));
  t.async_wait([&](std::error_code a_ec) {
    ec = a_ec;
    fired = true;
  });
  REQUIRE(t.cancel() == 1);
  ctx.run();

  REQUIRE(fired);
  REQUIRE(ec);   // a canceled wait reports an error, not a timeout
}
