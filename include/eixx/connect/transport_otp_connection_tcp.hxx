//----------------------------------------------------------------------------
/// \file connection_tcp.hxx
//----------------------------------------------------------------------------
/// \brief Implementation of TCP connectivity transport with an Erlang node.
//----------------------------------------------------------------------------
// Copyright (c) 2010 Serge Aleynikov <saleyn@gmail.com>
// Created: 2010-09-11
//----------------------------------------------------------------------------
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

#pragma once

#include <cassert>
#include <sys/utsname.h>
#include <openssl/md5.h>

namespace eixx {
namespace connect {

//------------------------------------------------------------------------------
// connection_tcp implementation
//------------------------------------------------------------------------------

template <class Handler, class Alloc>
void tcp_connection<Handler, Alloc>::start() 
{
  std::error_code l_nb_ec;
  m_stream.set_non_blocking(true, l_nb_ec);
  if (l_nb_ec) throw std::system_error(l_nb_ec);

    base_t::start(); // trigger on_connect callback
}

template <class Handler, class Alloc>
void tcp_connection<Handler, Alloc>::connect(
    uint32_t a_this_creation,
    atom a_this_node, atom a_remote_node, atom a_cookie)
{
    assert(a_this_node.to_string().find('@') != std::string::npos);

    if (a_remote_node.to_string().find('@') == std::string::npos)
        THROW_RUNTIME_ERROR("Invalid format of remote_node: " << a_remote_node);

    base_t::connect(a_this_creation, a_this_node, a_remote_node, a_cookie);

    //std::error_code err = ::asio::error::host_not_found;
    std::stringstream es;

    std::error_code ec;
    m_stream.close(ec);

    // First resolve remote host name and connect to EPMD to find out the
    // node's port number.

    const char* epmd_port_s = getenv("ERL_EPMD_PORT");

    auto epmd_port = (epmd_port_s != NULL) ? epmd_port_s : std::to_string(EPMD_PORT);
    auto host      = remote_hostname();

    m_state = CS_WAIT_RESOLVE;
    ::eixx::transport::spawn(this->io_context(),
        this->handshake(host, epmd_port));
}

//------------------------------------------------------------------------------
// Handshake
//
// connect() starts one coroutine, handshake(), that runs the whole sequence:
// resolve the host, ask epmd for the node's port, connect to the node, exchange
// names, answer the challenge, and check the acknowledgement. A failed step
// reports through on_connect_failure() and closes the socket. The messages are
// the ones the callback version used.
//------------------------------------------------------------------------------

template <class Handler, class Alloc>
::eixx::transport::task<void> tcp_connection<Handler, Alloc>::
handshake(std::string a_host, std::string a_epmd_port)
{
    // Keeps the connection alive until the handshake ends.
    auto self = this->shared_from_this();

    auto fail = [this](const std::string& a_msg) {
        this->handler()->on_connect_failure(this, a_msg);
        std::error_code ec;
        m_stream.close(ec);
    };
    // "<stage><remote node>': <message>"
    auto failed = [this](const char* a_stage, const std::error_code& a_ec) {
        std::stringstream ss;
        ss << a_stage << this->remote_nodename() << "': " << a_ec.message();
        return ss.str();
    };

    //--------------------------------------------------------------------------
    // Resolve the remote host and connect to epmd.
    //--------------------------------------------------------------------------
    try {
        m_endpoints = co_await m_resolver.resolve_co(a_host, a_epmd_port);
    } catch (const std::system_error& e) {
        fail(failed("Error resolving address of node '", e.code()));
        co_return;
    }

    if (m_endpoints.empty()) {
        std::stringstream ss;
        ss << "No addresses found for node '" << this->remote_nodename() << "'";
        fail(ss.str());
        co_return;
    }

    // Try each endpoint until one accepts the connection.
    m_state = CS_WAIT_EPMD_CONNECT;
    std::error_code l_ec;
    bool l_connected = false;
    for (const auto& l_ep : m_endpoints) {
        m_peer_endpoint = l_ep;
        try {
            co_await m_stream.connect_co(l_ep);
            l_connected = true;
            break;
        } catch (const std::system_error& e) {
            l_ec = e.code();
            std::error_code ec;
            m_stream.close(ec);
        }
    }
    if (!l_connected) {
        fail(failed("Error connecting to epmd at host '", l_ec));
        co_return;
    }

    //--------------------------------------------------------------------------
    // Ask epmd for the node's port.
    //--------------------------------------------------------------------------
    {
        std::string alivename = remote_alivename();
        char* w = m_buf_epmd;
        size_t sz = alivename.size();
        assert(sz < UINT16_MAX);
        uint16_t len = (uint16_t)sz + 1;
        put16be(w, len);
        put8(w,EI_EPMD_PORT2_REQ);
        strncpy(w, alivename.c_str(), sz);

        if (this->handler()->verbose() >= VERBOSE_TRACE) {
            std::stringstream ss;
            ss << "-> sending epmd port req for '" << alivename << "': "
               << to_binary_string(m_buf_epmd, len+2);
            this->handler()->report_status(REPORT_INFO, ss.str());
        }

        m_state = CS_WAIT_EPMD_WRITE_DONE;
        try {
            co_await m_stream.write_all_co(::eixx::transport::bytes_of(m_buf_epmd, len+2));
        } catch (const std::system_error& e) {
            fail(failed("Error writing to epmd at host '", e.code()));
            co_return;
        }
    }

    m_state = CS_WAIT_EPMD_REPLY;
    m_epmd_wr = m_buf_epmd;
    size_t l_got = 0;
    try {
        l_got = co_await m_stream.read_at_least_co(::eixx::transport::bytes_of(m_buf_epmd, sizeof(m_buf_epmd)), 2);
    } catch (const std::system_error& e) {
        fail(failed("Error reading response from epmd at host '", e.code()));
        co_return;
    }

    {
        const char* l_epmd_rd = m_buf_epmd;
        m_expect_size = 8;

        int res = get8(l_epmd_rd);
        if (res != EI_EPMD_PORT2_RESP) { // response type
            std::stringstream ss;
            ss << "Error unknown response from epmd at host '"
               << this->remote_nodename() << "': " << res;
            fail(ss.str());
            co_return;
        }

        int n = get8(l_epmd_rd);

        if (this->handler()->verbose() >= VERBOSE_TRACE) {
            std::stringstream ss;
            ss << "<- response from epmd: " << n
               << " (" << (n ? "failed" : "ok") << ')';
            this->handler()->report_status(REPORT_INFO, ss.str());
        }

        if (n) { // Got negative response
            std::stringstream ss;
            ss << "Node " << this->remote_nodename() << " not known to epmd!";
            fail(ss.str());
            co_return;
        }

        m_epmd_wr = m_buf_epmd + l_got;
        size_t got_bytes = l_got - 2;
        size_t need_bytes = m_expect_size > got_bytes ? m_expect_size - got_bytes : 0;
        if (need_bytes > 0) {
            try {
                size_t n2 = co_await m_stream.read_at_least_co(::eixx::transport::bytes_of(m_epmd_wr, sizeof(m_buf_epmd) - l_got), need_bytes);
                m_epmd_wr += n2;
            } catch (const std::system_error& e) {
                fail(failed("Error reading response body from epmd at host '", e.code()));
                co_return;
            }
        }
    }

    // Parse the port and the distribution version from the response.
    assert(m_epmd_wr - m_buf_epmd >= 10);
    {
        const char* l_epmd_rd = m_buf_epmd + 2;
        std::uint16_t port = get16be(l_epmd_rd);
        int ntype             = get8(l_epmd_rd);
        int proto             = get8(l_epmd_rd);
        uint16_t dist_high    = get16be(l_epmd_rd);
        uint16_t dist_low     = get16be(l_epmd_rd);
        m_dist_version        = (dist_high > EI_DIST_HIGH ? EI_DIST_HIGH : dist_high);

        if (this->handler()->verbose() >= VERBOSE_TRACE) {
            std::stringstream ss;
            ss << "<- epmd returned: port=" << port << ",ntype=" << ntype
               << ",proto=" << proto << ",dist_high=" << dist_high
               << ",dist_low=" << dist_low;
            this->handler()->report_status(REPORT_INFO, ss.str());
        }

        // Rebuilt rather than set: the backends' endpoints differ in whether
        // they have setters.
        std::error_code l_re_ec;
        auto l_peer = m_stream.remote_endpoint(l_re_ec);
        if (l_re_ec) throw std::system_error(l_re_ec);
        m_peer_endpoint = tcp_endpoint_t(l_peer.address(), port);
        std::error_code ec;
        m_stream.close(ec);

        if (m_dist_version <= 4) {
            std::stringstream ss;
            ss << "Incompatible version " << m_dist_version
               << " of remote node '" << this->remote_nodename() << "'";
            fail(ss.str());
            co_return;
        }
    }

    //--------------------------------------------------------------------------
    // Connect to the node's port.
    //--------------------------------------------------------------------------
    m_state = CS_WAIT_CONNECT;
    try {
        co_await m_stream.connect_co(m_peer_endpoint);
    } catch (const std::system_error& e) {
        std::stringstream ss;
        ss << "Cannot connect to node " << this->remote_nodename()
           << " at port " << m_peer_endpoint.port() << ": " << e.code().message();
        fail(ss.str());
        co_return;
    }

    if (this->handler()->verbose() >= VERBOSE_TRACE) {
        std::stringstream ss;
        ss << "<- TCP_OPEN (ok) from node '" << this->remote_nodename() << "'";
        this->handler()->report_status(REPORT_INFO, ss.str());
    }

    //--------------------------------------------------------------------------
    // Send our name.
    //--------------------------------------------------------------------------
    m_our_challenge = gen_challenge();

    auto flags = LOCAL_FLAGS;
#ifdef EI_DIST_5
    char tag = (m_dist_version == EI_DIST_5) ? 'n' : 'N';
#else
    char tag = 'n';
#endif
#ifdef DFLAG_NAME_ME
    if (this->local_nodename().empty()) {
        /* dynamic node name */
        tag = 'N'; /* presume ver 6 */
        flags |= DFLAG_NAME_ME;
    }
#endif

    uint16_t siz;
    if (tag == 'n')
        siz = 2 + 1 + 2 + 4 + this->local_nodename().size();
    else /* tag == 'N' */
        siz = 2 + 1 + 8 + 4 + 2 + this->local_nodename().size();

    if (siz > sizeof(m_buf_node)) {
        std::stringstream ss;
        ss << "-> SEND_NAME (error) nodename too long: " << this->local_nodename()
           << " [" << __FILE__ << ':' << __LINE__ << ']';
        fail(ss.str());
        co_return;
    }

    char* w = m_buf_node;
    put16be(w, siz - 2);
    put8(w, static_cast<uint8_t>(tag));
    if (tag == 'n') {
#ifdef EI_DIST_5
        m_dist_version = EI_DIST_5;
        put16be(w, EI_DIST_5); /* spec demands ver==5 */
#else
        m_dist_version = EI_DIST_LOW;
        put16be(w, EI_DIST_LOW); /* spec demands ver==5 */
#endif
        put32be(w, flags & 0xffffffff /* FlagsLow */);
    } else { /* tag == 'N' */
        put64be(w, flags);
        put32be(w, this->local_creation());
        put16be(w, this->local_nodename().size());
    }
    memcpy(w, this->local_nodename().c_str(), this->local_nodename().size());

    if (this->handler()->verbose() >= VERBOSE_TRACE) {
        std::stringstream ss;
        ss << "-> SEND_NAME sending creation=" << this->local_creation()
           << " to node '" << this->remote_nodename() << "': "
           << to_binary_string(m_buf_node, siz);
        this->handler()->report_status(REPORT_INFO, ss.str());
    }

    m_state = CS_WAIT_WRITE_CHALLENGE_DONE;
    try {
        co_await m_stream.write_all_co(::eixx::transport::bytes_of(m_buf_node, siz));
    } catch (const std::system_error& e) {
        fail(failed("-> SEND_NAME (error) sending name to node '", e.code()));
        co_return;
    }

    //--------------------------------------------------------------------------
    // Read the status.
    //--------------------------------------------------------------------------
    m_state = CS_WAIT_STATUS;
    try {
        l_got = co_await m_stream.read_at_least_co(::eixx::transport::bytes_of(m_buf_node, sizeof(m_buf_node)), 2);
    } catch (const std::system_error& e) {
        fail(failed("<- RECV_STATUS (error) reading status header from node '", e.code()));
        co_return;
    }

    m_node_rd = m_buf_node;
    m_expect_size = get16be(m_node_rd);

    if (m_expect_size > sizeof(m_buf_node) - 2) {
        std::stringstream ss;
        ss << "<- RECV_STATUS (error) in status length from node '"
           << this->remote_nodename() << "': " << m_expect_size;
        fail(ss.str());
        co_return;
    }

    m_node_wr = m_buf_node + l_got;

    {
        size_t got_bytes = static_cast<size_t>(m_node_wr - m_node_rd);
        size_t need_bytes = m_expect_size > got_bytes ? m_expect_size - got_bytes : 0;
        if (need_bytes > 0) {
            try {
                size_t n = co_await m_stream.read_at_least_co(::eixx::transport::bytes_of(m_node_wr, sizeof(m_buf_node) - static_cast<size_t>(m_node_wr - m_buf_node)), need_bytes);
                m_node_wr += n;
            } catch (const std::system_error& e) {
                fail(failed("<- RECV_STATUS (error) reading status body from node '", e.code()));
                co_return;
            }
        }
    }

    size_t got_bytes = static_cast<size_t>(m_node_wr - m_node_rd);
    assert(got_bytes >= 3);

    if (!this->local_nodename().empty()) {
        if (memcmp(m_node_rd, "sok", 3) != 0) {
            std::stringstream ss;
            ss << "<- RECV_STATUS (error) in auth status from node '"
               << this->remote_nodename() << "': " << std::string(m_node_rd, 1, got_bytes);
            fail(ss.str());
            co_return;
        }
    } else {
        /* dynamic node name */
        if (memcmp(m_node_rd, "snamed:", 7) != 0) {
            std::stringstream ss;
            ss << "<- RECV_STATUS (error) in auth status from node '"
               << this->remote_nodename() << "': " << std::string(m_node_rd, 1, got_bytes);
            fail(ss.str());
            co_return;
        }

        uint16_t nodename_len = get16be(m_node_rd);
        if (nodename_len > MAXNODELEN) {
            std::stringstream ss;
            ss << "<- RECV_STATUS (error) nodename too long from node '"
               << this->remote_nodename() << "': " << nodename_len;
            fail(ss.str());
            co_return;
        }
        atom l_this_node(m_node_rd, nodename_len);
        this->m_this_node = l_this_node;

        uint32_t l_cre = get32be(m_node_rd);
        this->m_this_creation = l_cre;
    }

    if (this->handler()->verbose() >= VERBOSE_TRACE) {
        std::stringstream ss;
        ss << "<- RECV_STATUS (ok) from node '" << this->remote_nodename()
           << "': version=" << m_dist_version
           << ", status=" << std::string(m_node_rd, 1, got_bytes);
        this->handler()->report_status(REPORT_INFO, ss.str());
    }

    //--------------------------------------------------------------------------
    // Read the challenge.
    //--------------------------------------------------------------------------
    m_state = CS_WAIT_CHALLENGE;

    m_node_rd += 3;
    got_bytes -= 3;
    if (got_bytes < 2) {
        try {
            size_t n = co_await m_stream.read_at_least_co(::eixx::transport::bytes_of(m_node_wr, sizeof(m_buf_node) - static_cast<size_t>(m_node_wr - m_buf_node)), 2);
            m_node_wr += n;
        } catch (const std::system_error& e) {
            fail(failed("<- RECV_CHALLENGE (error) reading challenge header from node '", e.code()));
            co_return;
        }
    }

    m_expect_size = get16be(m_node_rd);

#ifdef EI_DIST_5
    unsigned short l_size = (m_dist_version == EI_DIST_5) ? 11 : 19;
#else
    unsigned short l_size = 11;
#endif

    if (m_expect_size > static_cast<size_t>(MAXNODELEN + l_size) || m_expect_size > sizeof(m_buf_node) - 2) {
        std::stringstream ss;
        ss << "<- RECV_CHALLENGE (error) in challenge length from node '"
           << this->remote_nodename() << "': " << m_expect_size;
        fail(ss.str());
        co_return;
    }

    {
        size_t have = static_cast<size_t>(m_node_wr - m_node_rd);
        size_t need_bytes = m_expect_size > have ? m_expect_size - have : 0;
        if (need_bytes > 0) {
            try {
                size_t n = co_await m_stream.read_at_least_co(::eixx::transport::bytes_of(m_node_wr, sizeof(m_buf_node) - static_cast<size_t>(m_node_wr - m_buf_node)), need_bytes);
                m_node_wr += n;
            } catch (const std::system_error& e) {
                fail(failed("<- RECV_CHALLENGE (error) reading challenge body from node '", e.code()));
                co_return;
            }
        }
    }

    assert(static_cast<size_t>(m_node_wr - m_node_rd) >= m_expect_size);

    const char tag2 = static_cast<char>(get8(m_node_rd));
    if (tag2 != 'n' && tag2 != 'N') {
        std::stringstream ss;
        ss << "<- RECV_CHALLENGE (error) incorrect tag, "
           << "expected 'n' or 'N', got '" << tag2 << "' from node '"
           << this->remote_nodename() << "'";
        fail(ss.str());
        co_return;
    }

    size_t   nodename_len;
    uint16_t dist_version = m_dist_version;

    // See: https://github.com/erlang/otp/blob/OTP-24.0.5/lib/erl_interface/src/connect/ei_connect.c#L2478
    if (tag2 == 'n') { /* OLD */
        m_dist_version = get16be(m_node_rd);
#ifdef EI_DIST_5
        if (m_dist_version != EI_DIST_5) {
            std::stringstream ss;
            ss << "<- RECV_CHALLENGE 'n' (error) incorrect version from node '"
               << this->remote_nodename() << "': " << m_dist_version;
            fail(ss.str());
            co_return;
        }
#endif

        m_remote_flags     = get32be(m_node_rd);
        m_remote_challenge = get32be(m_node_rd);
        nodename_len       = static_cast<size_t>(m_node_wr - m_node_rd);
#ifndef EI_DIST_6
    }
#else
    } else { /* NEW */
        m_dist_version     = EI_DIST_6;
        m_remote_flags     = get64be(m_node_rd);
        m_remote_challenge = get32be(m_node_rd);
        m_node_rd          += 4; /* ignore peer 'creation' */
        nodename_len       = get16be(m_node_rd);

        if (nodename_len > static_cast<size_t>(m_node_wr - m_node_rd)) {
            std::stringstream ss;
            ss << "<- RECV_CHALLENGE 'N' (error) nodename too long from node '"
               << this->remote_nodename() << "': " << nodename_len;
            fail(ss.str());
            co_return;
        }
    }
#endif

    if (nodename_len > MAXNODELEN) {
        std::stringstream ss;
        ss << "<- RECV_CHALLENGE (error) nodename too long from node '"
           << this->remote_nodename() << "': " << nodename_len;
        fail(ss.str());
        co_return;
    }

    if (!(m_remote_flags & DFLAG_EXTENDED_REFERENCES)) {
        fail("<- RECV_CHALLENGE peer cannot handle extended references");
        co_return;
    }

    if (!(m_remote_flags & DFLAG_EXTENDED_PIDS_PORTS)) {
        fail("<- RECV_CHALLENGE peer cannot handle extended pids and ports");
        co_return;
    }

    if (!(m_remote_flags & DFLAG_NEW_FLOATS)) {
        fail("<- RECV_CHALLENGE peer cannot handle binary float encoding");
        co_return;
    }

    if (this->handler()->verbose() >= VERBOSE_TRACE) {
        std::stringstream ss;
        ss << "<- RECV_CHALLENGE (ok) version=" << m_dist_version
           << ", flags=" << m_remote_flags << ", challenge=" << m_remote_challenge;
        this->handler()->report_status(REPORT_INFO, ss.str());
    }

    uint8_t our_digest[16];
    gen_digest(m_remote_challenge, this->m_cookie.c_str(), our_digest);

    //--------------------------------------------------------------------------
    // Answer the challenge.
    //--------------------------------------------------------------------------
    char* w2 = m_buf_node;
    size_t siz2 = 0;

    // send complement (if dist_version upgraded in-flight)
    if (m_dist_version > dist_version) {
        siz2 += 2 + 1 + 4 + 4;
        put16be(w2, 9);
        put8(w2, 'c');
        put32be(w2, LOCAL_FLAGS >> 32 /* FlagsHigh */);
        put32be(w2, this->local_creation());
    }

    // send challenge reply
    siz2 += 2 + 1 + 4 + 16;
    put16be(w2, 21);
    put8(w2, 'r');
    put32be(w2, m_our_challenge);
    memcpy (w2, our_digest, 16);

    if (this->handler()->verbose() >= VERBOSE_TRACE) {
        std::stringstream ss;
        ss << "-> SEND_CHALLENGE_REPLY sending " << siz2 << " bytes: "
           << to_binary_string(m_buf_node, siz2);
        this->handler()->report_status(REPORT_INFO, ss.str());
    }

    m_state = CS_WAIT_WRITE_CHALLENGE_REPLY_DONE;
    try {
        co_await m_stream.write_all_co(::eixx::transport::bytes_of(m_buf_node, siz2));
    } catch (const std::system_error& e) {
        fail(failed("-> SEND_CHALLENGE_REPLY (error) sending reply to node '", e.code()));
        co_return;
    }

    //--------------------------------------------------------------------------
    // Check the acknowledgement.
    //--------------------------------------------------------------------------
    m_state = CS_WAIT_CHALLENGE_ACK;
    try {
        l_got = co_await m_stream.read_at_least_co(::eixx::transport::bytes_of(m_buf_node, sizeof(m_buf_node)), 2);
    } catch (const std::system_error& e) {
        std::stringstream ss;
        ss << "<- RECV_CHALLENGE_ACK (error) reading ack header from node '"
           << this->remote_nodename() << "': "
           << (util::to_std_error(e.code()) == make_error_code(util::eixx_error::eof)
               ? "Possibly bad cookie?" : e.code().message());
        fail(ss.str());
        co_return;
    }

    m_node_rd = m_buf_node;
    m_expect_size = get16be(m_node_rd);

    if (m_expect_size > sizeof(m_buf_node) - 2) {
        std::stringstream ss;
        ss << "<- RECV_CHALLENGE_ACK (error) in ack length from node '"
           << this->remote_nodename() << "': " << m_expect_size;
        fail(ss.str());
        co_return;
    }

    m_node_wr = m_buf_node + l_got;

    {
        size_t have = static_cast<size_t>(m_node_wr - m_node_rd);
        size_t need_bytes = m_expect_size > have ? m_expect_size - have : 0;
        if (need_bytes > 0) {
            try {
                size_t n = co_await m_stream.read_at_least_co(::eixx::transport::bytes_of(m_node_wr, sizeof(m_buf_node) - static_cast<size_t>(m_node_wr - m_buf_node)), need_bytes);
                m_node_wr += n;
            } catch (const std::system_error& e) {
                fail(failed("<- RECV_CHALLENGE_ACK (error) reading ack body from node '", e.code()));
                co_return;
            }
        }
    }

    assert(static_cast<size_t>(m_node_wr - m_node_rd) >= m_expect_size);

    const char ack_tag = static_cast<char>(get8(m_node_rd));
    if (this->handler()->verbose() >= VERBOSE_TRACE) {
        std::stringstream ss;
        ss << "<- RECV_CHALLENGE_ACK received (tag=" << ack_tag << "): "
           << to_binary_string(m_node_rd, m_expect_size-1);
        this->handler()->report_status(REPORT_INFO, ss.str());
    }

    if (ack_tag != 'a') {
        std::stringstream ss;
        ss << "<- RECV_CHALLENGE_ACK incorrect tag from '"
           << this->remote_nodename() << "', expected 'a' got '" << ack_tag << "'";
        fail(ss.str());
        co_return;
    }

    char her_digest[16], expected_digest[16];
    memcpy(her_digest, m_node_rd, 16);
    gen_digest(m_our_challenge, this->m_cookie.c_str(), (uint8_t*)expected_digest);
    if (memcmp(her_digest, expected_digest, 16) != 0) {
        std::stringstream ss;
        ss << "<- RECV_CHALLENGE_ACK authorization failure for node '"
           << this->remote_nodename() << "'!";
        fail(ss.str());
        co_return;
    }

  std::error_code l_opt_ec;
  m_stream.set_no_delay(true, l_opt_ec);
  if (!l_opt_ec) m_stream.set_keep_alive(true, l_opt_ec);
  if (l_opt_ec) throw std::system_error(l_opt_ec);

    m_state = CS_CONNECTED;

    this->start();
}

template <class Handler, class Alloc>
uint32_t tcp_connection<Handler, Alloc>::gen_challenge(void)
{
#if defined(__WIN32__)
    struct {
        SYSTEMTIME tv;
        DWORD cpu;
        int pid;
    } s;
    GetSystemTime(&s.tv);
    s.cpu  = GetTickCount();
    s.pid  = getpid();
    
#else
    struct { 
        struct timeval tv; 
        clock_t cpu; 
        pid_t pid; 
        long hid; 
        uid_t uid; 
        gid_t gid; 
        struct utsname name; 
    } s; 

    gettimeofday(&s.tv, 0); 
    uname(&s.name); 
    s.cpu  = clock(); 
    s.pid  = getpid(); 
    s.hid  = gethostid(); 
    s.uid  = getuid(); 
    s.gid  = getgid(); 
#endif
    return md_32((char*) &s, sizeof(s));
}

template <class Handler, class Alloc>
uint32_t tcp_connection<Handler, Alloc>::
md_32(char* string, size_t length)
{
    static_assert(MD5_DIGEST_LENGTH == 16);
    union {
        char c[MD5_DIGEST_LENGTH];
        unsigned x[4];
    } digest;
    MD5((unsigned char *) string, length, (unsigned char *) digest.c);
    return (digest.x[0] ^ digest.x[1] ^ digest.x[2] ^ digest.x[3]);
    return (digest.x[0] ^ digest.x[1] ^ digest.x[2] ^ digest.x[3]);
}

template <class Handler, class Alloc>
void tcp_connection<Handler, Alloc>::
gen_digest(unsigned challenge, const char cookie[], uint8_t digest[16])
{
    MD5_CTX c;
    char chbuf[21];
    snprintf(chbuf, sizeof(chbuf), "%u", challenge);
    MD5_Init(&c);
    MD5_Update(&c, (unsigned char *) cookie, (uint32_t) strlen(cookie));
    MD5_Update(&c, (unsigned char *) chbuf,  (uint32_t) strlen(chbuf));
    MD5_Final(digest, &c);
}

} // namespace connect
} // namespace eixx

