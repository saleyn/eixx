//----------------------------------------------------------------------------
/// \file transport_otp_connection_uds.hpp
//----------------------------------------------------------------------------
/// \brief Implementation of connection handling Unix Domain Socket 
///        communications.
/// Note that this UDS functionality is incomplete because Erlang doesn't
/// provide UDS connection setup by default.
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

#include <eixx/connect/transport_otp_connection.hpp>
#include <eixx/connect/transport/uds_config.hpp>

#if EIXX_HAS_UDS

namespace eixx {
namespace connect {

//----------------------------------------------------------------------------
/// \class uds_connection
/// \brief UDS connection channel
/// @todo This implementation wasn't tested, because the agent UDS
///       functionality is currently not implemented.
//----------------------------------------------------------------------------
template <class Handler, class Alloc>
class uds_connection
    : public connection<Handler, Alloc>
{
public:
    typedef connection<Handler, Alloc> base_t;

    uds_connection(::eixx::transport::io_context& a_svc, Handler* a_h, const Alloc& a_alloc)
        : connection<Handler, Alloc>(UDS, a_svc, a_h, a_alloc)
        , m_stream(a_svc)
    {}

    /// Get the socket associated with the connection.
    ::eixx::transport::task<std::size_t>
    stream_read_at_least(std::span<std::byte> a_buf, std::size_t a_min) override {
      return m_stream.read_at_least_co(a_buf, a_min);
    }

    ::eixx::transport::task<std::size_t>
    stream_write_all(std::deque<std::span<const std::byte>> a_bufs) override {
      return m_stream.write_all_co(std::move(a_bufs));
    }

    /// Called once the connect completes. A failure to set up the socket is
    /// reported through on_connect_failure, as a failed connect is.
    void start() {
        std::error_code l_nb_ec;
        m_stream.set_non_blocking(true, l_nb_ec);
        if (l_nb_ec) {
            this->handler()->on_connect_failure(this,
                "Error setting up socket to: " + m_uds_filename
                + ':' + l_nb_ec.message());
            return;
        }
        base_t::start();
    }

    void stop() { m_stream.close(); base_t::stop(); }

    std::string peer_address() const {
        return m_uds_filename;
    }

    int native_socket() {
        return m_stream.native_handle();
    }

    uint64_t remote_flags() const { return 0; }

private:
    /// Socket for the connection.
    ::eixx::transport::backend_t::uds_stream m_stream;
    std::string m_uds_filename;

    /// Starts an asynchronous connect. The node is notified through
    /// on_connect_failure if the connect fails, and start() runs if it succeeds.
    void connect(uint32_t a_this_creation, atom a_this_node, atom a_remote_nodename, atom a_cookie)
    {
        base_t::connect(a_this_creation, a_this_node, a_remote_nodename, a_cookie);

        auto endpoint = ::eixx::transport::backend_t::uds_stream::from_path(
            a_remote_nodename.to_string());
        auto s = a_remote_nodename.to_string();
        auto n = s.find_last_of('/');
        if (n != std::string::npos) s.erase(n);
        this->m_remote_nodename = atom(s);
        m_uds_filename = a_remote_nodename.to_string();

        auto self = this->shared_from_this();
        m_stream.async_connect(endpoint, [this, self](std::error_code a_ec) {
            if (a_ec) {
                this->handler()->on_connect_failure(this,
                    "Error connecting to: " + m_uds_filename + ':' + a_ec.message());
                return;
            }
            this->start();
        });
    }

};

//------------------------------------------------------------------------------
// implementation
//------------------------------------------------------------------------------

} // namespace connect
} // namespace eixx

#endif // EIXX_HAS_UDS
