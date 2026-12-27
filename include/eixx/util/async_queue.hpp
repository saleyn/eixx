//----------------------------------------------------------------------------
/// \file   async_queue.hpp
/// \author Serge Aleynikov
//----------------------------------------------------------------------------
/// \brief Multi-producer / single-consumer waitable queue.
//----------------------------------------------------------------------------
// Created: 2013-10-10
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

#include <chrono>
#include <stdexcept>
#include <deque>
#include <functional>
#include <mutex>
#include <vector>
#include <limits>
#include <memory>
#include <eixx/util/lockfree_queue.hpp>
#include <eixx/connect/transport/runtime.hpp>

#include <eixx/util/error.hpp>

namespace eixx {
namespace util {


/**
 * Implements an asyncronous multiple-writer-single-reader queue
 * for use with BOOST ASIO.
 */
template<typename T, typename Alloc = std::allocator<char>>
struct async_queue : std::enable_shared_from_this<async_queue<T, Alloc>>
{
    using queue_type = lockfree_queue<T, Alloc>;

    using async_handler =
        std::function<bool (T&, const std::error_code& ec)>;

  /// Called for each item taken from the queue. Returns true if the item was
  /// consumed; the filter then owns it and it is not returned to a caller.
  using consume_filter = std::function<bool (T&)>;
private:
    ::eixx::transport::io_context& m_io;
    queue_type                 m_queue;
    int                        m_batch_size;
    ::eixx::transport::timer_t m_timer;

    // Consumer side. Items are moved from m_queue in batches into m_pending,
    // so they can be handed out one at a time. A handler that stops a batch
    // leaves the rest in m_pending, and the next dequeue takes them first, so
    // order is kept. m_pending_mutex covers m_pending and m_scratch. Handlers
    // run outside the lock, so they may call back into the queue.
    mutable std::mutex         m_pending_mutex;
    std::deque<T>              m_pending;
    std::vector<T>             m_scratch;
  consume_filter             m_filter;

  /// Takes the next item that the filter does not consume, refilling
  /// m_pending from m_queue in one batch when it is empty. Returns false if
  /// no such item is available. The filter runs outside m_pending_mutex.
  bool take_one(T& a_value) {
    while (true) {
      {
        std::lock_guard<std::mutex> l_lock(m_pending_mutex);
        if (m_pending.empty()) {
          std::size_t l_n = m_queue.pop_bulk(m_scratch.data(), m_scratch.size());
          for (std::size_t i = 0; i < l_n; ++i)
            m_pending.push_back(std::move(m_scratch[i]));
        }
        if (m_pending.empty())
          return false;
        a_value = std::move(m_pending.front());
        m_pending.pop_front();
      }
      if (!m_filter || !m_filter(a_value))
        return true;
    }
  }

    /// True if an item is pending or queued. Approximate, like queue empty().
    bool has_items() const {
        std::lock_guard<std::mutex> l_lock(m_pending_mutex);
        return !m_pending.empty() || !m_queue.empty();
    }

    int dec_repeat_count(int n) {
        return n == std::numeric_limits<int>::max() || !n ? n : n-1;
    }

    // Dequeue up to m_batch_size of items and for each one call
    // m_wait_handler
    template <typename Handler>
    void process_queue(const Handler& h, [[maybe_unused]] const std::error_code& ec,
                       std::chrono::milliseconds repeat, int repeat_count) {
        // Process up to m_batch_size items waiting on the queue.
        // For each dequeued item call m_wait_handler

        int  i = 0;        // Number of handler invocations

        T value;
        while (i < m_batch_size && take_one(value)) {
            i++;
            repeat_count = dec_repeat_count(repeat_count);
            if (!h(value, std::error_code()))
                return;
        }

        static const auto s_timeout =
            std::make_error_code(std::errc::timed_out);

        auto pthis = this->shared_from_this();

        // If we reached the batch size and queue has more data
        // to process - give up the time slice and reschedule the handler
        if (i == m_batch_size && has_items()) {
            ::eixx::transport::post(m_io, [pthis, h, repeat, repeat_count]() {
                (*pthis)(h, std::make_error_code(std::errc::operation_canceled), repeat, repeat_count);
            });
            return;
        } else if (!i && !h(value, s_timeout)) {
            // If we haven't processed any data and the timer was canceled.
            // Invoke the callback to see if we need to remove the handler.
            return;
        }

        // Items were already counted above. A timeout tick (i == 0) still counts.
        int n = i ? repeat_count : dec_repeat_count(repeat_count);

        // If requested repeated timer, schedule new timer invocation
        if (repeat > std::chrono::milliseconds(0) && n > 0) {
            m_timer.cancel();
            m_timer.expires_after(repeat);
            m_timer.async_wait(
                [pthis, h, repeat, n]
                (const std::error_code& a_ec) {
                    (*pthis)(h, a_ec, repeat, n);
                });
        }
    }

    // Called by io_context on timeout of m_timer
    template <typename Handler>
    void operator() (const Handler& h, const std::error_code& ec,
                     std::chrono::milliseconds repeat, int repeat_count) {
        process_queue(h, ec, repeat, repeat_count);
    }

public:
    /// The allocator argument is kept for source compatibility. Queue blocks
    /// are allocated through a default-constructed Alloc (see lockfree_queue).
    async_queue(::eixx::transport::io_context& a_io,
        int a_batch_size = 16, [[maybe_unused]] const Alloc& a_alloc = Alloc())
        : m_io(a_io)
        , m_queue()
        , m_batch_size(a_batch_size)
        , m_timer(a_io)
        , m_scratch(static_cast<std::size_t>(a_batch_size > 0 ? a_batch_size : 1))
    {}

    ~async_queue() {
        reset();
    }

    void reset() {
        cancel();

        T value;
        while (take_one(value));
    }

    int  batch_size() const { return m_batch_size; }
    void batch_size(int sz) { m_batch_size = sz;   }

    bool cancel() {
        return m_timer.cancel() != 0;
    }

    bool enqueue(T const& data, bool notify = true) {
        if (!m_queue.push(data))
            return false;

        if (!notify) return true;

        m_timer.cancel();

        return true;
    }

    bool dequeue(T& value) {
        return take_one(value);
    }

  /// Sets the filter that consumes items before they reach a caller.
  void filter(const consume_filter& a_filter) { m_filter = a_filter; }

  /// Returns the filter set by filter(), or an empty function.
  const consume_filter& filter() const { return m_filter; }

    /// Call \a a_on_data handler asyncronously on next message in the queue.
    ///
    /// @returns true if the call was handled synchronously
    template <typename Handler>
    bool async_dequeue(const Handler& a_on_data, int repeat_count = 0) {
        return async_dequeue(a_on_data, std::chrono::milliseconds(-1), repeat_count);
    }

    /// Call \a a_on_data handler asyncronously on next message in the queue.
    ///
    /// @returns true if the call was handled synchronously
    template <typename Handler>
    bool async_dequeue(const Handler& a_on_data,
        std::chrono::milliseconds a_wait_duration = std::chrono::milliseconds(-1),
        int repeat_count = 0)
    {
        T value;
        if (take_one(value)) {
            if (!a_on_data(value, std::error_code()))
                return true;
            if (repeat_count > 0) --repeat_count;
        }

        if (!repeat_count)
            return true;

        auto rep = repeat_count < 0 ? std::numeric_limits<int>::max() : repeat_count;

        std::chrono::milliseconds timeout =
            a_wait_duration < std::chrono::milliseconds(0)
                ? std::chrono::milliseconds::max()
                : a_wait_duration;

        if (timeout == std::chrono::milliseconds(0))
            ::eixx::transport::post(m_io, [this, a_on_data, timeout, rep]() {
                (*this->shared_from_this())(
                    a_on_data, std::error_code(), timeout, rep);
            });
        else {
            m_timer.cancel();
            m_timer.expires_after(timeout);
            auto pthis = this->shared_from_this();
            m_timer.async_wait(
                [pthis, a_on_data, timeout, rep]
                (const std::error_code& e) {
                    (*pthis)(a_on_data, e, timeout, rep);
                }
            );
        }

        return false;
    }
};

} // namespace util
} // namespace eixx
