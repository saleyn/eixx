/*
***** BEGIN LICENSE BLOCK *****

Copyright 2010 Serge Aleynikov <saleyn at gmail dot com>

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

***** END LICENSE BLOCK *****
*/
#include <eixx/alloc_std.hpp>
#include <eixx/eixx.hpp>
#include <functional>
#include <iostream>

#include <eixx/connect/test_helper.hpp>

using namespace eixx;

void usage(char* exe) {
    printf("Usage: %s -n NODE -r REMOTE_NODE [-c COOKIE] [-v VERBOSE] [-t RECONNECT_SECS]\n"
           "    -v VERBOSE          - verboseness: none|debug|message|wire|trace\n"
           "    -t RECONNECT_SECS   - reconnect timeout between reconnect attempts\n"
           "                          (default: 0 - no reconnecting)\n"
           , exe);
    exit(1);
}

void on_status([[maybe_unused]] otp_node& a_node, [[maybe_unused]] const otp_connection* a_con,
        report_level a_level, const std::string& s)
{
    static const char* s_levels[] = {"INFO   ", "WARNING", "ERROR  "};
    std::cerr << s_levels[a_level] << "| " << s << std::endl;
}

std::shared_ptr<otp_mailbox> g_io_server;
std::shared_ptr<otp_mailbox> g_main;

static atom g_rem_node;

static const atom S  = atom("S");
static const atom N1 = atom("N1");
static const atom N2 = atom("N2");
static const atom N3 = atom("N3");

void on_connect(otp_connection* a_con, const std::string& a_error) {
    if (!a_error.empty()) {
        std::cout << a_error << std::endl;
        return;
    }

    if (g_rem_node != a_con->remote_nodename())
        throw eixx::err_connection("Connection from the wrong node: " +
                                   a_con->remote_nodename().to_string());

    // Make sure that remote node has a process registered as "test".
    // Try sending a message to it.
    g_main->send_rpc(a_con->remote_nodename(), "erlang", "now", list::make());

    // Send an rpc request to print a string. The remote
    g_io_server->send_rpc_cast(a_con->remote_nodename(), atom("io"), atom("put_chars"),
        list::make("This is a test string"), &g_io_server->self());

    g_io_server->send_rpc_cast(a_con->remote_nodename(), atom("io"), atom("put_chars"),
        list::make("DONE"), &g_io_server->self());
}

void on_disconnect(
    otp_node& a_node, const otp_connection& a_con,
    atom a_remote_node, [[maybe_unused]] const std::error_code& err)
{
    std::cout << "Disconnected from remote node " << a_remote_node << std::endl;
    if (a_con.reconnect_timeout() == 0)
        a_node.stop();
}

// Messages to the 'main' mailbox
bool on_msg(otp_mailbox& a_mbox, eixx::transport_msg*& a_msg)
{
    static const eterm s_now_pattern  = eterm::format("{rex, {N1, N2, N3}}");
    static const eterm s_stop         = atom("stop");

    if (!a_msg)
        return true;

    varbind l_binding;

    const eterm& l_msg = a_msg->msg();

    if (l_msg.match(s_now_pattern, &l_binding)) {
        struct timeval tv =
            { l_binding[N1]->to_long() * 1000000 +
              l_binding[N2]->to_long(),
              static_cast<int>(l_binding[N3]->to_long()) };
        struct tm tm;
        localtime_r(&tv.tv_sec, &tm);
        printf(
#ifdef __APPLE__
            "Server time: %02d:%02d:%02d.%06d\n",
#else
            "Server time: %02d:%02d:%02d.%06ld\n",
#endif
            tm.tm_hour, tm.tm_min, tm.tm_sec, tv.tv_usec);

        std::cout << "Sending DONE message" << std::endl;
        g_io_server->send_rpc_cast(g_rem_node, "io", "put_chars",
            list::make("DONE"), &g_io_server->self());
    } else if (l_msg.match(s_stop)) {
        a_mbox.node().stop();
        return false;
    } else
        std::cout << "Unhandled message: " << l_msg << std::endl;

    return true;
}

bool on_io(otp_mailbox& a_mbox, eixx::transport_msg*& a_msg)
{
    static const eterm s_put_chars = eterm::format("{io_request,_,_,{put_chars,S}}");

    if (!a_msg)
        return true;

    varbind l_binding;
    if (s_put_chars.match(a_msg->msg(), &l_binding)) {
        std::cerr << "I/O request from server: "
                    << l_binding[S]->to_string() << std::endl;
        auto s = l_binding[S]->to_string();
        if (s == "<<\"DONE\">>")
            a_mbox.node().stop();
    }
    else
        std::cerr << "I/O server got a message: " << a_msg->msg() << std::endl;

    return true;
}

int main(int argc, char* argv[]) {
    if (argc < 2)
        usage(argv[0]);

    const char* nodename = NULL, *remote = NULL, *use_cookie = "";
    connect::verbose_type verbose = connect::verboseness::level();
    int reconnect_secs = 0;

    for (int i = 1; i < argc && argv[i][0] == '-'; i++) {
        if (strcmp(argv[i], "-n") == 0 && i < argc-1)
            nodename = argv[++i];
        else if (strcmp(argv[i], "-r") == 0 && i < argc-1)
            remote = argv[++i];
        else if (strcmp(argv[i], "-c") == 0 && i < argc-1)
            use_cookie = argv[++i];
        else if (strcmp(argv[i], "-v") == 0 && i < argc-1)
            verbose = connect::verboseness::parse(argv[++i]);
        else if (strcmp(argv[i], "-t") == 0 && i < argc-1)
            reconnect_secs = atoi(argv[++i]);
        else
            usage(argv[0]);
    }

    if (!nodename || !remote)
        usage(argv[0]);

    ::eixx::transport::io_context io_context;
    otp_node node(io_context, nodename, use_cookie);
    node.verbose(verbose);
    node.on_status     = on_status;
    node.on_disconnect = on_disconnect;

    g_io_server.reset(node.create_mailbox("io_server"));
    g_main     .reset(node.create_mailbox("main"));
    g_rem_node = atom(remote);

    node.connect(on_connect, g_rem_node, reconnect_secs);

    //otp_connection::connection_type* transport = a_con->transport();
    g_io_server->async_receive(on_io,
        // IO Request
        std::chrono::milliseconds(-1), -1);

    //node.send_rpc(self, g_rem_node, atom("shell_default"), atom("ls"),
    //              list::make(), &g_io_server);
    g_main->async_receive(on_msg, std::chrono::seconds(5), -1);

    node.run();

    // The mailboxes are globals. Release them while the node is alive, or
    // their destructors run during exit() and use the destroyed node.
    g_main.reset();
    g_io_server.reset();

    return 0;
}
