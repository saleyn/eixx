//----------------------------------------------------------------------------
/// \file  test_transport_order.cpp
//----------------------------------------------------------------------------
/// \brief Message ordering and delivery over TCP to an Erlang peer node.
///
/// eixx connects out to a real `erl` node, which records the integers it
/// receives and prints them. The test checks that the sequence arrives in
/// order and without loss; the result is read from the peer's stdout.
///
/// A second test checks the other direction: the peer sends messages back
/// over the connection eixx opened. Erlang links are bidirectional, so no
/// inbound listener is needed.
//----------------------------------------------------------------------------

#include <catch2/catch_test_macros.hpp>
#include "test_alloc.hpp"
#include <eixx/eixx.hpp>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>
#include <unistd.h>

using namespace eixx;

namespace {

const int s_message_count = 1000;
const char* s_peer_name   = "eixx_order_peer";
const char* s_cookie      = "eixx_order_cookie";
const char* s_recv_name   = "eixx_order_test";

std::string short_hostname()
{
  char buf[256] = {0};
  if (gethostname(buf, sizeof(buf) - 1) != 0)
  return "localhost";
  std::string h(buf);
  auto dot = h.find('.');
  return dot == std::string::npos ? h : h.substr(0, dot);
}

// Parse the "ORDER [1,2,...]" line printed by the peer.
bool parse_order(const std::string& a_out, std::vector<long>& a_seq)
{
  auto pos = a_out.find("ORDER [");
  if (pos == std::string::npos)
  return false;
  pos += 7;
  auto end = a_out.find(']', pos);
  if (end == std::string::npos)
  return false;
  std::string body = a_out.substr(pos, end - pos);
  size_t start = 0;
  while (start < body.size()) {
    auto comma = body.find(',', start);
    if (comma == std::string::npos)
    comma = body.size();
    a_seq.push_back(std::atol(body.substr(start, comma - start).c_str()));
    start = comma + 1;
  }
  return true;
}

#if EIXX_HAS_UDS
//-----------------------------------------------------------------------------
// Echo server for the UDS test. Copies every byte it reads back to the peer.
// Errors (including the peer closing) end the loop.
//-----------------------------------------------------------------------------
::eixx::transport::task<void>
uds_echo_server(::eixx::transport::backend_t::uds_acceptor& a_acc)
{
  try {
    co_await a_acc.accept_co();
    auto l_sock = a_acc.take_accepted();
    char l_buf[4096];
    for (;;) {
      std::size_t l_n = co_await l_sock.read_at_least_co(
        ::eixx::transport::bytes_of(l_buf, sizeof(l_buf)), 1);
      co_await l_sock.write_all_co(::eixx::transport::bytes_of(l_buf, l_n));
    }
  } catch (const std::system_error&) {
    // Peer closed or the test stopped the io context.
  }
}
#endif // EIXX_HAS_UDS

} // namespace

TEST_CASE("test_tcp_ordering_to_erlang_peer")
{
  const std::string host = short_hostname();
  const std::string peer_node = std::string(s_peer_name) + "@" + host;

  // The peer collects integers in arrival order until it gets 'done', then
  // prints them and halts. The timeout kills it if the test hangs.
  std::string eval =
  "F = fun(G, Acc) -> receive done -> "
  "io:format(\"ORDER ~w~n\", [lists:reverse(Acc)]), halt(); "
  "N when is_integer(N) -> G(G, [N|Acc]) end end, "
  "register(" + std::string(s_recv_name) + ", spawn(fun() -> F(F, []) end)), "
  "io:format(\"READY~n\")."; 
  std::string cmd =
  "timeout 60 erl -sname " + std::string(s_peer_name) +
  " -noshell -setcookie " + s_cookie + " -eval '" + eval + "'";

  FILE* peer = popen(cmd.c_str(), "r");
  REQUIRE(peer != NULL);

  // Wait until the peer's receiver is registered. The node name appears in
  // epmd before the -eval runs, so sending earlier loses the messages.
  bool ready = false;
  char ready_line[256];
  while (!ready && fgets(ready_line, sizeof(ready_line), peer))
  ready = strstr(ready_line, "READY") != NULL;
  do { INFO("Erlang peer " << peer_node << " did not become ready"); REQUIRE(ready); } while (false);

  ::eixx::transport::io_context io;
  otp_node node(io, "eixx_order@" + host, s_cookie);

  bool connected = false;
  ::eixx::transport::timer_t stop_timer(io);
  std::string connect_error;
  otp_mailbox::pointer sender(node.create_mailbox(atom("order_sender")));

  node.connect(
    [&]([[maybe_unused]] otp_connection* a_con, const std::string& a_error) {
      if (!a_error.empty()) {
        connect_error = a_error;
        node.stop();
        return;
      }
      connected = true;
      for (int i = 1; i <= s_message_count; ++i)
      sender->send(atom(peer_node), atom(s_recv_name), eterm(i));
      sender->send(atom(peer_node), atom(s_recv_name), eterm(atom("done")));
      // Stop after the writes have had time to finish. Re-arming the timer
      // cancels the fallback wait below, which then does nothing.
      stop_timer.expires_after(std::chrono::seconds(5));
      stop_timer.async_wait([&node](const std::error_code& a_ec) {
        if (!a_ec)
        node.stop();
      });
    },
    atom(peer_node), atom(s_cookie), 0);

  // Fallback: stop if the connection never completes.
  stop_timer.expires_after(std::chrono::seconds(30));
  stop_timer.async_wait([&node](const std::error_code& a_ec) {
    if (!a_ec)
    node.stop();
  });

  node.run();

  do { INFO("connect to " << peer_node << " failed: " << connect_error); REQUIRE(connect_error.empty()); } while (false);
  REQUIRE(connected);

  std::string output;
  char line[1024];
  while (fgets(line, sizeof(line), peer))
  output += line;
  pclose(peer);

  std::vector<long> seq;
  do { INFO("no ORDER line from peer; output was: " << output); REQUIRE(parse_order(output, seq)); } while (false);
  REQUIRE((static_cast<size_t>(s_message_count)) == (seq.size()));
  for (int i = 0; i < s_message_count; ++i)
  REQUIRE((static_cast<long>(i + 1)) == (seq[i]));
}

// A peer with a different cookie must reject the handshake. The connection
// reports the failure through the connect callback and never connects.
TEST_CASE("test_tcp_wrong_cookie_is_rejected")
{
  const std::string host = short_hostname();
  const std::string peer_node = std::string(s_peer_name) + "@" + host;

  // The peer prints READY once it is registered with epmd, then stays up long
  // enough for the handshake to run. halt() ends it after that.
  std::string eval = "io:format(\"READY~n\"), timer:sleep(5000), halt().";
  std::string cmd =
  "timeout 60 erl -sname " + std::string(s_peer_name) +
  " -noshell -setcookie " + s_cookie + " -eval '" + eval + "'";

  FILE* peer = popen(cmd.c_str(), "r");
  REQUIRE(peer != NULL);

  bool ready = false;
  char ready_line[256];
  while (!ready && fgets(ready_line, sizeof(ready_line), peer))
  ready = strstr(ready_line, "READY") != NULL;
  do { INFO("Erlang peer " << peer_node << " did not become ready"); REQUIRE(ready); } while (false);

  ::eixx::transport::io_context io;
  otp_node node(io, "eixx_bad@" + host, "not_the_cookie");

  bool connected = false;
  std::string connect_error;
  ::eixx::transport::timer_t stop_timer(io);

  node.connect(
    [&]([[maybe_unused]] otp_connection* a_con, const std::string& a_error) {
      if (!a_error.empty()) {
        connect_error = a_error;
      } else {
        connected = true;
      }
      node.stop();
    },
    atom(peer_node), atom("not_the_cookie"), 0);

  // Fallback: stop if the connect callback never runs.
  stop_timer.expires_after(std::chrono::seconds(30));
  stop_timer.async_wait([&node](const std::error_code& a_ec) {
    if (!a_ec)
    node.stop();
  });

  node.run();
  pclose(peer);

  do { INFO("connect callback was never invoked"); REQUIRE(!connect_error.empty()); } while (false);
  REQUIRE(!connected);
}

//-----------------------------------------------------------------------------
// The peer replies over the connection that eixx opened. Erlang distribution
// links are bidirectional, so no inbound listener is needed.
//-----------------------------------------------------------------------------
TEST_CASE("test_tcp_peer_replies_to_local_mailbox")
{
  const std::string host = short_hostname();
  const std::string peer_node = std::string(s_peer_name) + "@" + host;
  const std::string back_node = "eixx_back@" + host;
  const std::string srv_name  = "eixx_reply_srv";
  const std::string reply_to  = "reply_box";
  const int reply_count = 5;

  // On ping, the peer sends integers 1..5 to {reply_box, eixx_back@host},
  // waits for them to leave the node, and halts.
  std::string eval =
  "F = fun(G) -> receive ping -> io:format(\"PING~n\"), "
  "[{" + reply_to + ", '" + back_node + "'} ! I || I <- lists:seq(1, " +
  std::to_string(reply_count) + ")], io:format(\"SENT~n\"), "
  "timer:sleep(1000), halt() end end, "
  "register(" + srv_name + ", spawn(fun() -> F(F) end)), "
  "io:format(\"READY~n\").";
  std::string cmd =
  "timeout 60 erl -sname " + std::string(s_peer_name) +
  " -noshell -setcookie " + s_cookie + " -eval '" + eval + "'";

  FILE* peer = popen(cmd.c_str(), "r");
  REQUIRE(peer != NULL);

  bool ready = false;
  char ready_line[256];
  while (!ready && fgets(ready_line, sizeof(ready_line), peer))
  ready = strstr(ready_line, "READY") != NULL;
  do { INFO("Erlang peer " << peer_node << " did not become ready"); REQUIRE(ready); } while (false);

  ::eixx::transport::io_context io;
  otp_node node(io, back_node, s_cookie);
  ::eixx::transport::timer_t stop_timer(io);

  std::string status_log;
  node.on_status = [&status_log](otp_node&, const otp_connection*,
                                 report_level, const std::string& a_msg) {
    status_log += a_msg + "\n";
  };

  std::vector<long> received;
  bool timed_out = false;
  bool connected = false;
  std::string connect_error;

  otp_mailbox::pointer reply_box(node.create_mailbox(atom(reply_to)));
  REQUIRE(reply_box);

  auto on_reply = [&]([[maybe_unused]] otp_mailbox& a_mbox,
                      eixx::transport_msg*& a_msg) -> bool {
    if (!a_msg) {
      timed_out = true;
      node.stop();
      return false;
    }
    received.push_back(a_msg->msg().to_long());
    if (static_cast<int>(received.size()) == reply_count) {
      node.stop();
      return false;
    }
    return true;
            };

  node.connect(
    [&]([[maybe_unused]] otp_connection* a_con, const std::string& a_error) {
      if (!a_error.empty()) {
        connect_error = a_error;
        node.stop();
        return;
      }
      connected = true;
      reply_box->async_receive(on_reply, std::chrono::seconds(20), reply_count);
      reply_box->send(atom(peer_node), atom(srv_name), eterm(atom("ping")));
    },
    atom(peer_node), atom(s_cookie), 0);

  // Fallback: stop if the connection or the replies never complete.
  stop_timer.expires_after(std::chrono::seconds(30));
  stop_timer.async_wait([&node](const std::error_code& a_ec) {
    if (!a_ec)
    node.stop();
  });

  node.run();

  std::string peer_output;
  char peer_line[1024];
  while (fgets(peer_line, sizeof(peer_line), peer))
  peer_output += peer_line;
  pclose(peer);

  INFO("peer output: " << peer_output);
  INFO("node status: " << status_log);
  do { INFO("connect to " << peer_node << " failed: " << connect_error); REQUIRE(connect_error.empty()); } while (false);
  REQUIRE(connected);
  do { INFO("timed out after " << received.size() << " replies"); REQUIRE(!timed_out); } while (false);
  REQUIRE(received.size() == static_cast<std::size_t>(reply_count));
  for (int i = 0; i < reply_count; ++i)
  REQUIRE(received[i] == i + 1);
}

#if EIXX_HAS_UDS
//-----------------------------------------------------------------------------
// The node sends numbered messages to its own mailbox over a UDS connection.
// An echo server returns the bytes, so the messages come back through the
// read loop. Checks the order and that nothing is lost.
//-----------------------------------------------------------------------------
TEST_CASE("test_uds_ordering_echo")
{
  namespace fs = std::filesystem;
  const int count = 200;

  fs::path l_dir = fs::temp_directory_path() /
  ("eixx_uds_" + std::to_string(::getpid()));
  fs::create_directories(l_dir);
  const std::string l_sock = (l_dir / "peer").string();
  std::error_code l_fec;
  fs::remove(l_sock, l_fec);
  const std::string l_peer = "uds://" + l_sock;

  ::eixx::transport::io_context io;
  ::eixx::transport::backend_t::uds_acceptor l_acc(io, l_sock);
  ::eixx::transport::spawn(io, uds_echo_server(l_acc));

  otp_node node(io, "eixx_uds@localhost", s_cookie);
  otp_mailbox::pointer box(node.create_mailbox(atom("uds_echo")));
  REQUIRE(box);

  ::eixx::transport::timer_t stop_timer(io);
  std::vector<long> received;
  bool timed_out = false;
  bool connected = false;
  std::string connect_error;

  auto on_msg = [&]([[maybe_unused]] otp_mailbox& a_mbox,
                    eixx::transport_msg*& a_msg) -> bool {
            if (!a_msg) {
              timed_out = true;
              node.stop();
              return false;
            }
            received.push_back(a_msg->msg().to_long());
            if (static_cast<int>(received.size()) == count) {
              node.stop();
              return false;
            }
            return true;
  };

  node.connect(
    [&]([[maybe_unused]] otp_connection* a_con, const std::string& a_error) {
      if (!a_error.empty()) {
        connect_error = a_error;
        node.stop();
        return;
      }
      connected = true;
      // A UDS connection calls this handler before node.connect() has stored
      // it, so sending here would fail. Post the sends to run after that.
      ::eixx::transport::post(io, [&box, &l_peer, &on_msg]() {
        box->async_receive(on_msg, std::chrono::seconds(20), count);
        for (int i = 1; i <= count; ++i)
        box->send(atom(l_peer), atom("uds_echo"), eterm(i));
      });
    },
    atom(l_peer), atom(s_cookie), 0);

  stop_timer.expires_after(std::chrono::seconds(30));
  stop_timer.async_wait([&node](const std::error_code& a_ec) {
    if (!a_ec)
    node.stop();
  });

  node.run();
  fs::remove(l_sock, l_fec);
  fs::remove_all(l_dir, l_fec);

  do { INFO("connect to " << l_peer << " failed: " << connect_error); REQUIRE(connect_error.empty()); } while (false);
  REQUIRE(connected);
  do { INFO("timed out after " << received.size() << " messages"); REQUIRE(!timed_out); } while (false);
  REQUIRE(received.size() == static_cast<std::size_t>(count));
  for (int i = 0; i < count; ++i)
  REQUIRE(received[i] == i + 1);
}
#endif // EIXX_HAS_UDS
