//----------------------------------------------------------------------------
/// \file  test_node_api.cpp
//----------------------------------------------------------------------------
/// \brief Checks that the public node callback signatures still compile.
///
/// This is a compile-time check of the public API, so it must keep building
/// unchanged across the transport refactoring. It does not open a connection.
//----------------------------------------------------------------------------

#include <catch2/catch_test_macros.hpp>
#include "test_alloc.hpp"
#include <eixx/eixx.hpp>

using namespace eixx;

namespace {

void on_status_cb([[maybe_unused]] otp_node& a_node,
                  [[maybe_unused]] const otp_connection* a_con,
                  [[maybe_unused]] report_level a_level,
                  [[maybe_unused]] const std::string& a_msg)
{
}

void on_disconnect_cb([[maybe_unused]] otp_node& a_node,
                      [[maybe_unused]] const otp_connection& a_con,
                      [[maybe_unused]] atom a_remote,
                      [[maybe_unused]] const std::error_code& a_ec)
{
}

bool on_msg_cb([[maybe_unused]] otp_mailbox& a_mbox,
               [[maybe_unused]] eixx::transport_msg*& a_msg)
{
  return true;
}

// Each way of calling connect() must resolve to one overload.
using connect_cb = void (*)(otp_connection*, const std::string&);
static_assert(requires(otp_node& a_node, connect_cb a_cb, atom a_name) {
  a_node.connect(a_cb, a_name);
  a_node.connect(a_cb, a_name, 5);
  a_node.connect(a_cb, a_name, atom("cookie"));
  a_node.connect(a_cb, a_name, atom("cookie"), 5);
});

} // namespace

TEST_CASE("test_node_callback_signatures")
{
  ::eixx::transport::io_context io;
  otp_node node(io, "api_check@localhost", "api_cookie");

  node.on_status     = on_status_cb;
  node.on_disconnect = on_disconnect_cb;

  otp_mailbox::pointer mbox(node.create_mailbox(atom("api_check")));
  REQUIRE(mbox);
  // Registers the handler only; no message is delivered here.
  mbox->async_receive(on_msg_cb, std::chrono::milliseconds(0), -1);
  mbox->cancel_async_receive();
}
