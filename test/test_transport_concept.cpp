//----------------------------------------------------------------------------
/// \file  test_transport_concept.cpp
//----------------------------------------------------------------------------
/// \brief Compile-time checks of the transport concept.
///
/// A stub transport that provides every operation must satisfy the concept. A
/// stub whose stream lacks the read operation must not. The checks are
/// static_asserts, so a failure stops the build.
//----------------------------------------------------------------------------

#include <catch2/catch_test_macros.hpp>
#include <eixx/connect/transport/concept.hpp>
#include <string>

namespace {

struct stub_endpoint {};

// Socket state and TCP options, shared by the stub streams.
#define STUB_SOCKET_OPS(EP) \
  void close(std::error_code&) {} \
  void set_non_blocking(bool, std::error_code&) {} \
  int native_handle() { return 0; } \
  EP remote_endpoint(std::error_code&) { return {}; } \
  void set_no_delay(bool, std::error_code&) {} \
  void set_keep_alive(bool, std::error_code&) {}

// A stream with every required operation.
struct stub_stream {
  using endpoint = stub_endpoint;
  template <typename H> void async_connect(const endpoint&, H&&) {}
  template <typename H> void async_read_some(std::span<std::byte>, H&&) {}
  template <typename H> void async_write_some(std::span<const std::byte>, H&&) {}
  void close() {}
  STUB_SOCKET_OPS(endpoint)
};

// A stream that lacks async_read_some.
struct stub_stream_no_read {
  using endpoint = stub_endpoint;
  template <typename H> void async_connect(const endpoint&, H&&) {}
  template <typename H> void async_write_some(std::span<const std::byte>, H&&) {}
  void close() {}
  STUB_SOCKET_OPS(endpoint)
};

// A resolver with the required operation.
struct stub_resolver {
  using endpoint = stub_endpoint;
  template <typename H>
  void async_resolve(const std::string&, const std::string&, H&&) {}
};

// A resolver that lacks async_resolve.
struct stub_resolver_no_resolve {
  using endpoint = stub_endpoint;
};

struct stub_acceptor {
  template <typename H> void async_accept(H&&) {}
  void close() {}
};

struct stub_timer {
  void expires_after(std::chrono::milliseconds) {}
  template <typename H> void async_wait(H&&) {}
  void cancel() {}
};

struct stub_transport {
  using tcp_stream   = stub_stream;
  using tcp_acceptor = stub_acceptor;
  using tcp_resolver = stub_resolver;
  using uds_stream   = stub_stream;
  using timer        = stub_timer;
};

struct stub_transport_no_read {
  using tcp_stream   = stub_stream_no_read;
  using tcp_acceptor = stub_acceptor;
  using tcp_resolver = stub_resolver;
  using uds_stream   = stub_stream_no_read;
  using timer        = stub_timer;
};

struct stub_transport_no_resolve {
  using tcp_stream   = stub_stream;
  using tcp_acceptor = stub_acceptor;
  using tcp_resolver = stub_resolver_no_resolve;
  using uds_stream   = stub_stream;
  using timer        = stub_timer;
};

} // namespace

TEST_CASE("test_transport_concept_stub_satisfies")
{
  static_assert(eixx::transport::stream<stub_stream>);
  static_assert(eixx::transport::acceptor<stub_acceptor>);
  static_assert(eixx::transport::timer<stub_timer>);
  static_assert(eixx::transport::socket_ops<stub_stream>);
  static_assert(eixx::transport::tcp_options<stub_stream>);
  static_assert(eixx::transport::resolver<stub_resolver>);
  static_assert(eixx::transport::transport<stub_transport>);
  CHECK(true);
}

TEST_CASE("test_transport_concept_rejects_missing_read")
{
  static_assert(!eixx::transport::stream<stub_stream_no_read>);
  static_assert(!eixx::transport::transport<stub_transport_no_read>);
  CHECK(true);
}

TEST_CASE("test_transport_concept_rejects_missing_resolve")
{
  static_assert(!eixx::transport::resolver<stub_resolver_no_resolve>);
  static_assert(!eixx::transport::transport<stub_transport_no_resolve>);
  CHECK(true);
}
