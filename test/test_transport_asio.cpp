//----------------------------------------------------------------------------
/// \file  test_transport_asio.cpp
//----------------------------------------------------------------------------
/// \brief Checks the asio transport backend against the transport concept.
///
/// The concept checks are compile-time. The runtime checks use the real
/// standalone Asio objects behind the adapters: a timer fires, and a TCP loopback
/// connects, accepts, and exchanges bytes.
//----------------------------------------------------------------------------

#include <catch2/catch_test_macros.hpp>
#include <asio.hpp>
#include "test_alloc.hpp"
#include <eixx/connect/transport/default.hpp>
#include <array>
#include <exception>
#include <span>
#include <string>

namespace tr = eixx::transport;
namespace ta = eixx::transport::asio;

static_assert(tr::transport<ta::backend>);
static_assert(tr::transport<eixx::default_transport>);

TEST_CASE("test_asio_timer_fires")
{
  ::asio::io_context io;
  ta::timer_adapter t(io);
  bool fired = false;
  t.expires_after(std::chrono::milliseconds(1));
  t.async_wait([&fired](std::error_code a_ec) { fired = !a_ec; });
  io.run();
  CHECK(fired);
}

TEST_CASE("test_asio_tcp_loopback")
{
  ::asio::io_context io;
  ta::acceptor_adapter acc(io,
                           ::asio::ip::tcp::endpoint(::asio::ip::address_v4::loopback(), 0));
  auto port = acc.local_endpoint().port();
  REQUIRE(port != 0);

  ta::backend::tcp_stream client(io);
  const std::string payload = "eixx";
  std::array<std::byte, 16> rbuf{};
  std::size_t received = 0;
  std::error_code connect_ec, accept_ec, write_ec, read_ec;
  bool connected = false, accepted = false, written = false, read = false;

  // Server reads what the client writes.
  ta::backend::tcp_stream* server = nullptr;
  std::unique_ptr<ta::backend::tcp_stream> server_holder;

  acc.async_accept([&](std::error_code a_ec) {
    accept_ec = a_ec;
    accepted = true;
    if (a_ec)
    return;
    server_holder = std::make_unique<ta::backend::tcp_stream>(acc.take_accepted());
    server = server_holder.get();
    server->async_read_some(rbuf, [&](std::error_code a_rec, std::size_t a_n) {
      read_ec = a_rec;
      received = a_n;
      read = true;
    });
  });

  client.async_connect(
    ::asio::ip::tcp::endpoint(::asio::ip::address_v4::loopback(), port),
    [&](std::error_code a_ec) {
      connect_ec = a_ec;
      connected = true;
      if (a_ec)
      return;
      std::span<const std::byte> out(
        reinterpret_cast<const std::byte*>(payload.data()), payload.size());
      client.async_write_some(out, [&](std::error_code a_wec, std::size_t) {
        write_ec = a_wec;
        written = true;
      });
    });

  io.run();

  REQUIRE(connected);
  CHECK(!connect_ec);
  REQUIRE(accepted);
  CHECK(!accept_ec);
  CHECK(written);
  CHECK(!write_ec);
  REQUIRE(read);
  CHECK(!read_ec);
  REQUIRE((payload.size()) == (received));
  CHECK(std::string(reinterpret_cast<const char*>(rbuf.data()), received) == payload);

  client.close();
  if (server)
  server->close();
  acc.close();
}

// The same TCP loopback as above, written as one coroutine over the awaitable
// forms of the adapters.
TEST_CASE("test_asio_tcp_loopback_awaitable")
{
  ::asio::io_context io;
  ta::acceptor_adapter acc(io,
                           ::asio::ip::tcp::endpoint(::asio::ip::address_v4::loopback(), 0));
  const auto port = acc.local_endpoint().port();
  REQUIRE(port != 0);

  const std::string payload = "eixx";
  std::array<std::byte, 16> rbuf{};
  std::size_t received = 0;
  bool ok = false;
  std::exception_ptr failure;

  // Server: accept one connection, read the payload.
  ::asio::co_spawn(io, [&]() -> ::asio::awaitable<void> {
    try {
      co_await acc.accept_co();
      ta::backend::tcp_stream server = acc.take_accepted();
      received = co_await server.read_some_co(rbuf);
    } catch (...) {
      failure = std::current_exception();
    }
  }, ::asio::detached);

  // Client: connect, write the payload.
  ::asio::co_spawn(io, [&]() -> ::asio::awaitable<void> {
    try {
      ta::backend::tcp_stream client(io);
      co_await client.connect_co(
        ::asio::ip::tcp::endpoint(::asio::ip::address_v4::loopback(), port));
      std::span<const std::byte> out(
        reinterpret_cast<const std::byte*>(payload.data()), payload.size());
      co_await client.write_some_co(out);
      ok = true;
    } catch (...) {
      failure = std::current_exception();
    }
  }, ::asio::detached);

  io.run();

  if (failure)
  std::rethrow_exception(failure);
  CHECK(ok);
  CHECK(received == payload.size());
}

// A timer awaited in a coroutine fires.
TEST_CASE("test_asio_timer_awaitable")
{
  ::asio::io_context io;
  ta::timer_adapter t(io);
  bool fired = false;
  t.expires_after(std::chrono::milliseconds(1));
  ::asio::co_spawn(io, [&]() -> ::asio::awaitable<void> {
    co_await t.wait_co();
    fired = true;
  }, ::asio::detached);
  io.run();
  CHECK(fired);
}
