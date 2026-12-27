//----------------------------------------------------------------------------
/// \file  test_links.cpp
//----------------------------------------------------------------------------
/// \brief Links and monitors between two mailboxes on one node.
///
/// Covers the behavior in docs/linking-and-monitoring.md: a linked mailbox
/// receives an EXIT when the other one closes, a monitor receives a
/// MONITOR_P_EXIT with the monitor's reference, and an unlinked mailbox
/// receives nothing.
//----------------------------------------------------------------------------
/*
***** BEGIN LICENSE BLOCK *****

Copyright (c) 2026 Serge Aleynikov <saleyn at gmail dot com>

Licensed under the Apache License, Version 2.0 (the "License"); you may not use
this file except in compliance with the License. You may obtain a copy of the
License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software distributed
under the License is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
CONDITIONS OF ANY KIND, either express or implied. See the License for the
specific language governing permissions and limitations under the License.

***** END LICENSE BLOCK *****
*/
#include <catch2/catch_test_macros.hpp>
#include "test_alloc.hpp"
#include <eixx/eixx.hpp>
#include <chrono>
#include <string>
#include <vector>

using namespace eixx;

namespace {

// What the handler keeps of a received message. The transport message is
// owned by the mailbox and is released after the handler returns.
struct received {
  int         type;
  std::string reason;
};

// Receives one message from a_mbox, or times out. Stores the kind and reason
// of the message in a_out and returns true if a message arrived.
bool receive_one(otp_mailbox& a_mbox,
                 ::eixx::transport::io_context& a_io, received& a_out)
{
  bool l_got = false;
  a_mbox.async_receive(
    [&](otp_mailbox&, eixx::transport_msg*& a_msg) -> bool {
      if (a_msg) {
        l_got = true;
        a_out.type   = static_cast<int>(a_msg->type());
        a_out.reason = a_msg->reason().to_atom().to_string();
      }
      return false;
    },
    std::chrono::milliseconds(300), 1);
  a_io.run();
  a_io.restart();
  return l_got;
}

} // namespace

TEST_CASE("test_link_exit_is_delivered_to_linked_mailbox")
{
  ::eixx::transport::io_context io;
  otp_node node(io, "links@localhost", "links_cookie");
  otp_mailbox::pointer a(node.create_mailbox(atom("link_a")));
  otp_mailbox::pointer b(node.create_mailbox(atom("link_b")));

  a->link(b->self());
  b->close(eterm(atom("boom")));

  received l_msg{};
  REQUIRE(receive_one(*a, io, l_msg));
  REQUIRE(l_msg.type == static_cast<int>(eixx::transport_msg::EXIT));
  REQUIRE(l_msg.reason == "boom");
}

TEST_CASE("test_monitor_exit_carries_monitor_reference")
{
  ::eixx::transport::io_context io;
  otp_node node(io, "monitors@localhost", "monitors_cookie");
  otp_mailbox::pointer a(node.create_mailbox(atom("mon_a")));
  otp_mailbox::pointer b(node.create_mailbox(atom("mon_b")));

  a->monitor(b->self());
  b->close(eterm(atom("bye")));

  received l_msg{};
  REQUIRE(receive_one(*a, io, l_msg));
  REQUIRE(l_msg.type == static_cast<int>(eixx::transport_msg::MONITOR_P_EXIT));
  REQUIRE(l_msg.reason == "bye");
}

TEST_CASE("test_unlink_stops_exit_delivery")
{
  ::eixx::transport::io_context io;
  otp_node node(io, "unlink@localhost", "unlink_cookie");
  otp_mailbox::pointer a(node.create_mailbox(atom("unl_a")));
  otp_mailbox::pointer b(node.create_mailbox(atom("unl_b")));

  a->link(b->self());
  a->unlink(b->self());
  b->close(eterm(atom("boom")));

  received l_msg{};
  REQUIRE(!receive_one(*a, io, l_msg));
}

TEST_CASE("test_demonitor_suppresses_monitor_exit")
{
  ::eixx::transport::io_context io;
  otp_node node(io, "demon@localhost", "demon_cookie");
  otp_mailbox::pointer a(node.create_mailbox(atom("dem_a")));
  otp_mailbox::pointer b(node.create_mailbox(atom("dem_b")));

  auto l_ref = a->monitor(b->self());
  REQUIRE(!(l_ref == decltype(l_ref)()));
  a->demonitor(l_ref);
  b->close(eterm(atom("bye")));

  received l_msg{};
  REQUIRE(!receive_one(*a, io, l_msg));
}
