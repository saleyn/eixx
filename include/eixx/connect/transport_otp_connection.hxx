//----------------------------------------------------------------------------
/// \file transport_otp_connection.hxx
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
#include <eixx/connect/transport_otp_connection_tcp.hpp>
#include <eixx/connect/transport_otp_connection_uds.hpp>
#include <eixx/marshal/endian.hpp>
#include <eixx/marshal/trace.hpp>
#include <eixx/util/string_util.hpp>
#include <eixx/marshal/string.hpp>
//#include <misc/eiext.h>                 // see erl_interface/src

namespace eixx {
namespace connect {

using eixx::marshal::trace;

template <class Handler, class Alloc>
const size_t connection<Handler, Alloc>::s_header_size = 4;

template <class Handler, class Alloc>
const char   connection<Handler, Alloc>::s_header_magic = static_cast<char>(132);

template <class Handler, class Alloc>
const eterm<Alloc> connection<Handler, Alloc>::s_null_cookie;

template <class Handler, class Alloc>
typename connection<Handler, Alloc>::pointer
connection<Handler, Alloc>::create(
    ::eixx::transport::io_context& a_svc,
    Handler*            a_h,
    uint32_t            a_this_creation,
    atom                a_this_node,
    atom                a_node,
    atom                a_cookie,
    const Alloc&        a_alloc)
{
    assert(a_this_node.to_string().find('@') != std::string::npos);

    std::string addr(a_node.to_string());

    connection_type con_type = parse_connection_type(addr);

    switch (con_type) {
        case TCP:
            if (addr.find('@') == std::string::npos)
                THROW_RUNTIME_ERROR("Invalid node name " << a_node);
            break;
        case UDS:
#if !EIXX_HAS_UDS
            THROW_RUNTIME_ERROR("UDS transport is not available on this platform: " << a_node);
#endif
            if (addr.find_last_of('/') == std::string::npos)
                THROW_RUNTIME_ERROR("Invalid node name " << a_node);
            break;
        default:
            THROW_RUNTIME_ERROR("Invalid node transport type: " << a_node);
    }

    pointer p;
    switch (con_type) {
        case TCP:  p.reset(new tcp_connection<Handler, Alloc>(a_svc, a_h, a_alloc));  break;
#if EIXX_HAS_UDS
        case UDS:  p.reset(new uds_connection<Handler, Alloc>(a_svc, a_h, a_alloc));  break;
#endif
        default:   THROW_RUNTIME_ERROR("Not implemented! (proto=" << con_type << ')');
    }

    p->connect(a_this_creation, a_this_node, atom(addr), a_cookie);
    return p;
}

template <class Handler, class Alloc>
connection_type
connection<Handler, Alloc>::parse_connection_type(std::string& s)
{
    size_t pos = s.find("://", 0);
    if (pos == std::string::npos)
        return TCP;
    std::string a = s.substr(0, pos);
    const char* types[] = {"UNDEFINED", "tcp", "uds"};
    for (size_t i=1; i < sizeof(types)/sizeof(char*); ++i)
        if (iequals_ascii(a, types[i])) {
            s = s.substr(pos+1);
            return static_cast<connection_type>(i);
        }
    THROW_RUNTIME_ERROR("Unknown connection type: " << s);
}

template <class Handler, class Alloc>
void connection<Handler, Alloc>::
handle_write(const std::error_code& err)
{
    if (m_connection_aborted) {
        if (unlikely(verbose() >= VERBOSE_TRACE))
            m_handler->report_status(REPORT_INFO,
                "Connection aborted - exiting connection::handle_write");
        return;
    }

    if (unlikely(bool(err))) {
        if (verbose() >= VERBOSE_TRACE) {
            std::stringstream s;
            s << "connection::handle_write(" << err.value() << ')';
            m_handler->report_status(REPORT_INFO, s.str());
        }
        // We use operation_aborted as a user-initiated connection reset,
        // therefore check to substitute the error since bytes_transferred == 0
        // means a connection loss.
        std::error_code e = err == std::errc::operation_canceled
            ? std::make_error_code(std::errc::not_connected) : err;
        stop(e);
        return;
    }
    auto& q = m_out_msg_queue[writing_queue()];
    for (auto it  = q.begin(), end = q.end(); it != end; ++it) {
        const char* p = reinterpret_cast<const char*>((*it).data());
        // Don't forget to adjust for the header magic byte.
        assert(*(p - 1) == s_header_magic);
        m_allocator.deallocate(
            const_cast<char*>(p-1), (*it).size()+1);
    }
    m_out_msg_queue[writing_queue()].clear();
    m_is_writing = false;
    do_write_internal();
}

template <class Handler, class Alloc>
void connection<Handler, Alloc>::
handle_read(const std::error_code& err, size_t bytes_transferred)
{
    if (unlikely(verbose() >= VERBOSE_WIRE)) {
        std::stringstream s;
        s << "connection::handle_read(transferred="
          << bytes_transferred << ", got_header="
          << (m_got_header ? "true" : "false")
          << ", rd_buf.size=" << m_rd_buf.capacity()
          << ", rd_ptr=" << (m_rd_ptr - &m_rd_buf[0])
          << ", rd_end=" << (m_rd_end - &m_rd_buf[0])
          << ", rd_capacity=" << rd_capacity()
          << ", pkt_sz=" << m_packet_size << " (ec="
          << err.value() << ')';
        m_handler->report_status(REPORT_INFO, s.str());
    }

    if (unlikely(m_connection_aborted)) {
        if (verbose() >= VERBOSE_WIRE) {
            m_handler->report_status(REPORT_INFO,
                "Connection aborted - exiting connection::handle_read");
        }
        return;
    } else if (unlikely(bool(err))) {
        // We use operation_aborted as a user-initiated connection reset,
        // therefore check to substitute the error since bytes_transferred == 0
        // means a connection loss.
        std::error_code e =
            err == std::errc::operation_canceled && bytes_transferred == 0
            ? std::make_error_code(std::errc::not_connected) : err;
        stop(e);
        return;
    }

    m_rd_end += bytes_transferred;

    if (!m_got_header) {
        size_t len = rd_length();

        m_got_header = len >= s_header_size;

        if (m_got_header) {
            // Make sure that the buffer size is large enouch to store
            // next message.
            m_packet_size = cast_be<uint32_t>(m_rd_ptr);
            if (m_packet_size > m_rd_buf.capacity()-s_header_size) {
                size_t begin_offset = static_cast<uintptr_t>(m_rd_ptr - &m_rd_buf[0]);
                m_rd_buf.reserve(begin_offset + m_packet_size + s_header_size);
                m_rd_ptr = &m_rd_buf[0] + begin_offset;
                m_rd_end = m_rd_ptr + len;
            }
        }
    }

  // Signed on purpose: the buffer can hold more than one complete packet,
  // so the difference is negative. With unsigned arithmetic it wrapped to a
  // huge value and the loop below never ran.
  auto need_bytes_left = [this]() -> long {
    return m_got_header
      ? static_cast<long>(m_packet_size + s_header_size) - static_cast<long>(rd_length())
      : static_cast<long>(s_header_size) - static_cast<long>(rd_length());
  };
  long need_bytes = need_bytes_left();

    /*
    if (unlikely(verbose() >= VERBOSE_WIRE))
        std::cout << "  pkt_size=" << m_packet_size << ", need=" << need_bytes
                  << ", rd_ptr=" << (m_rd_ptr - &m_rd_buf[0])
                  << ", rd_end=" << (m_rd_end - &m_rd_buf[0])
                  << ", length=" << rd_length()
                  << ", rd_buf.size=" << m_rd_buf.capacity()
                  << ", got_header=" << (m_got_header ? "true" : "false")
                  << ", " << to_binary_string(m_rd_ptr, std::min(rd_length(), 25lu)) << "..."
                  << std::endl;
    */

    // Process all messages in the buffer
    while (m_got_header && need_bytes <= 0) {
        m_rd_ptr += s_header_size;
        m_in_msg_count++;

        try {
            if (unlikely(verbose() >= VERBOSE_WIRE)) {
                std::cout << " MsgCnt=" << m_in_msg_count
                          << ", pkt_size=" << m_packet_size << ", need=" << need_bytes
                          << ", rd_buf.size=" << m_rd_buf.capacity()
                          << ", rd_ptr=" << (m_rd_ptr - &m_rd_buf[0])
                          << ", rd_end=" << (m_rd_end - &m_rd_buf[0])
                          << ", len=" << rd_length()
                          << ", rd_capacity=" << rd_capacity()
                          << std::endl;
                to_binary_string(
                    std::cout << "client <- server: ", m_rd_ptr, m_packet_size) << std::endl;
            }

            // Decode the packet into a message and dispatch it.
            process_message(m_rd_ptr, m_packet_size);

        } catch (std::exception& e) {
            ON_ERROR_CALLBACK(this,
                "Error processing packet from server: " << e.what() << std::endl << "  ";
                to_binary_string(m_rd_ptr, m_packet_size));
        }
        m_rd_ptr     += m_packet_size;
        m_got_header  = rd_length() >= long(s_header_size);
        if (m_got_header) {
            m_packet_size = cast_be<uint32_t>(m_rd_ptr);
            need_bytes    = need_bytes_left();
        }
    }
  if (!m_got_header) need_bytes = need_bytes_left();
    bool crunched = false;

    if (m_rd_ptr == m_rd_end) {
        m_rd_ptr = &m_rd_buf[0];
        m_rd_end = m_rd_ptr;
        m_packet_size = s_header_size;
        need_bytes    = static_cast<long>(m_packet_size);
    } else if ((m_rd_ptr - (&m_rd_buf[0] + s_header_size)) > 0) {
        // Crunch the buffer by copying leftover bytes to the beginning of the buffer.
        const size_t len = static_cast<uintptr_t>(m_rd_end - m_rd_ptr);
        char* begin = &m_rd_buf[0];
        if (likely(static_cast<uintptr_t>(m_rd_ptr - begin) < len))
            memcpy(begin, m_rd_ptr, len);
        else
            memmove(begin, m_rd_ptr, len);
        m_rd_ptr = begin;
        m_rd_end = begin + len;
        crunched = true;
    }

    if (unlikely(verbose() >= VERBOSE_WIRE)) {
        std::stringstream s;
        s << "Scheduling connection::async_read(offset="
          << (m_rd_end-&m_rd_buf[0])
          << ", capacity=" << rd_capacity() << ", pkt_size="
          << m_packet_size << ", need=" << need_bytes
          << ", got_header=" << (m_got_header ? "true" : "false")
          << ", crunched=" << (crunched ? "true" : "false")
          << ", aborted=" << (m_connection_aborted ? "true" : "false") << ')';
        m_handler->report_status(REPORT_INFO, s.str());
    }

  // read_loop() performs the next read with this minimum size.
  m_read_need = static_cast<std::size_t>(need_bytes > 0 ? need_bytes : 1);
}

template <class Handler, class Alloc>
::eixx::transport::task<void> connection<Handler, Alloc>::
read_loop([[maybe_unused]] std::shared_ptr<connection> a_self)
{
  for (;;) {
    std::span<std::byte> l_buf = ::eixx::transport::bytes_of(m_rd_end, rd_capacity());
    std::error_code ec;
    std::size_t     n = 0;
    try {
      n = co_await stream_read_at_least(l_buf, m_read_need);
    } catch (const std::system_error& e) {
      ec = util::to_std_error(e.code());
    }
    handle_read(ec, n);
    if (ec || m_connection_aborted)
      co_return;
  }
}

template <class Handler, class Alloc>
::eixx::transport::task<void> connection<Handler, Alloc>::
write_loop([[maybe_unused]] std::shared_ptr<connection> a_self,
           std::deque<std::span<const std::byte>> a_buffers)
{
  std::error_code ec;
  try {
    co_await stream_write_all(a_buffers);
  } catch (const std::system_error& e) {
    ec = util::to_std_error(e.code());
  }
  handle_write(ec);
}

/// Decode distributed Erlang message.  The message must be fully
/// stored in \a mbuf.
/// Note: TICK message is represented by msg type = 0, in this case \a a_cntrl_msg
/// and \a a_msg are invalid.
/// @return message type
/// @throws err_decode_exception
template <class Handler, class Alloc>
int connection<Handler, Alloc>::
transport_msg_decode(const char *mbuf, size_t len, transport_msg<Alloc>& a_tm)
{
    const char* s = mbuf;
    int version;
    uintptr_t index = 0;

    if (unlikely(len == 0)) // This is TICK message
        return ERL_TICK;

    /* now decode header */
    /* pass-through, version, control tuple header, control message type */
    if (unlikely(get8(s) != ERL_PASS_THROUGH)) {
        size_t n = len < 65 ? len : 64;
        std::string str = std::string("Missing pass-through flag in message")
                      + to_binary_string(mbuf, n);
        throw err_decode_exception(str, index, (long)len);
    }

    if (unlikely(ei_decode_version(s, (int*)&index, &version) || version != ERL_VERSION_MAGIC))
        throw err_decode_exception("Invalid control message magic number", index, version);

    tuple<Alloc> cntrl(s, index, len, m_allocator);

    long t = cntrl[0].to_long();
    assert(t <= INT_MAX);
    int msgtype = (int)t;

    bool l_known = msgtype <= ERL_MONITOR_P_EXIT
                || msgtype == ERL_UNLINK_ID || msgtype == ERL_UNLINK_ID_ACK;
    if (unlikely(msgtype <= ERL_TICK) || unlikely(!l_known))
        throw err_decode_exception("Invalid message type", index, msgtype);

    static const uint32_t types_with_payload = 1 << ERL_SEND
                                             | 1 << ERL_REG_SEND
                                             | 1 << ERL_SEND_TT
                                             | 1 << ERL_REG_SEND_TT;
    if (likely((1 << msgtype) & types_with_payload)) {
        assert(index <= INT_MAX);
        if (unlikely(ei_decode_version(s, (int*)&index, &version)) || unlikely((version != ERL_VERSION_MAGIC)))
            throw err_decode_exception("Invalid message magic number", index, version);

        eterm<Alloc> msg(s, index, len, m_allocator);
        a_tm.set(msgtype, cntrl, &msg);
    } else {
        a_tm.set(msgtype, cntrl);
    }

    return msgtype;
}

template <class Handler, class Alloc>
void connection<Handler, Alloc>::
process_message(const char* a_buf, size_t a_size)
{
    transport_msg<Alloc> tm;
    int msgtype = transport_msg_decode(a_buf, a_size, tm);

    switch (msgtype) {
        case ERL_TICK: {
            // Reply with TOCK packet
            char* data = allocate(s_header_size);
            bzero(data, s_header_size);
            std::span<const std::byte> b(reinterpret_cast<const std::byte*>(data), s_header_size);
            do_write(b);
            break;
        }
        case ERL_UNLINK_ID:
            send_unlink_id_ack(tm);
            break;
        case ERL_UNLINK_ID_ACK:
            // Acknowledgement of an unlink we did not request: nothing to do.
            break;
        /*
        case ERL_SEND:
        case ERL_REG_SEND:
        case ERL_LINK:
        case ERL_UNLINK:
        case ERL_GROUP_LEADER:
        case ERL_EXIT:
        case ERL_EXIT2:
        case ERL_NODE_LINK:
        case ERL_MONITOR_P:
        case ERL_DEMONITOR_P:
        case ERL_MONITOR_P_EXIT:
            ...
            break;
        */
        default:
            if (unlikely(verbose() >= VERBOSE_MESSAGE)) {
                if (unlikely(verbose() >= VERBOSE_WIRE)) {
                    std::stringstream s;
                    s << "Got transport msg - (cntrl): " << tm.cntrl();
                    m_handler->report_status(REPORT_INFO, s.str());
                }
                if (tm.has_msg()) {
                    std::stringstream s;
                    s << "Got transport msg - (msg):   " << tm.msg();
                    m_handler->report_status(REPORT_INFO, s.str());
                }
            }
            m_handler->on_message(this, tm);
    }
}

template <class Handler, class Alloc>
void connection<Handler, Alloc>::
send_unlink_id_ack(const transport_msg<Alloc>& a_tm)
{
  const tuple<Alloc>& l_cntrl = a_tm.cntrl();
  // Received: {UNLINK_ID, Id, From, To}. Reply: {UNLINK_ID_ACK, Id, To, From}.
  tuple<Alloc> l_ack =
    tuple<Alloc>::make(ERL_UNLINK_ID_ACK, l_cntrl[1], l_cntrl[3], l_cntrl[2], m_allocator);
  transport_msg<Alloc> l_msg;
  l_msg.set(ERL_UNLINK_ID_ACK, l_ack);
  send(l_msg);
}

template <class Handler, class Alloc>
void connection<Handler, Alloc>::
send(const transport_msg<Alloc>& a_msg)
{
    if (!check_connected(&a_msg.msg()))
        return;

    eterm<Alloc> l_cntrl(a_msg.cntrl());
    bool   l_has_msg= a_msg.has_msg();
    size_t cntrl_sz = l_cntrl.encode_size(0, true);
    size_t msg_sz   = l_has_msg ? a_msg.msg().encode_size(0, true) : 0;
    size_t sz       = cntrl_sz + msg_sz + 1 /*passthrough*/ + 4 /*len*/;
    char*  data     = allocate(sz);
    char*  s        = data;
    assert(sz-4 <= UINT32_MAX);
    uint32_t len = (uint32_t)sz - 4;
    put32be(s, len);
    *s++ = ERL_PASS_THROUGH;
    l_cntrl.encode(s, cntrl_sz, 0, true);
    if (l_has_msg)
        a_msg.msg().encode(s + cntrl_sz, msg_sz, 0, true);

    if (unlikely(verbose() >= VERBOSE_MESSAGE)) {
        std::stringstream ss;
        ss << "SEND cntrl="
           << l_cntrl.to_string() << (l_has_msg ? ", msg=" : "")
           << (l_has_msg ? a_msg.msg().to_string() : std::string(""));
        m_handler->report_status(REPORT_INFO, ss.str());
    }
    //if (unlikely(verbose() >= VERBOSE_WIRE))
    //    std::cout << "SEND " << sz << " bytes " << to_binary_string(data, sz) << std::endl;

    std::span<const std::byte> b(reinterpret_cast<const std::byte*>(data), sz);
    ::eixx::transport::post(m_io_context, 
        std::bind(&connection<Handler, Alloc>::do_write, this->shared_from_this(), b));
}

} // namespace connect
} // namespace eixx

