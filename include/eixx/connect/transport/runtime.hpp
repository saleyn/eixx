//----------------------------------------------------------------------------
/// \file  runtime.hpp
//----------------------------------------------------------------------------
/// \brief The event loop, coroutine, spawn, post and timer types of the build.
///
/// The connection layer, the mailboxes and the async queue use these names
/// instead of a backend's own. Each build has one backend. The `asio` backend
/// uses `::asio::io_context`, and the `corosio` backend (EIXX_TRANSPORT_COROSIO)
/// uses `::boost::corosio::io_context`.
//----------------------------------------------------------------------------

#pragma once

#include <chrono>
#include <memory>
#include <utility>

#if defined(EIXX_TRANSPORT_COROSIO)
#include <eixx/connect/transport/corosio/transport.hpp>

namespace eixx::transport {

using io_context = ::boost::corosio::io_context;

/// Coroutine type of the connection layer.
template <typename T>
using task = ::boost::capy::task<T>;

/// One-shot timer type.
using timer_t = corosio::timer;

/// The transport backend of this build.
using backend_t = corosio::backend;

/// Starts a coroutine on \a a_ctx. The coroutine is not waited for.
inline void spawn(io_context& a_ctx, task<void> a_task)
{
  corosio::detail::spawn(a_ctx, std::move(a_task));
}

namespace detail {

/// A work node that runs a function once. The executor queues it, so the
/// function runs from the event loop and never inside the caller. A zero-length
/// delay coroutine does not give that: it completes inline, so a posted function
/// that posts again would recurse without bound.
template <typename F>
class post_node : public ::boost::capy::work_node {
public:
  explicit post_node(F a_f)
    : m_fn(std::move(a_f))
  {
    resume = [](::boost::capy::work_node* a_n) {
      std::unique_ptr<post_node> l_self(static_cast<post_node*>(a_n));
      l_self->m_fn();
    };
    destroy = [](::boost::capy::work_node* a_n) {
      delete static_cast<post_node*>(a_n);
    };
  }

  const F& fn() const { return m_fn; }
  void fn(const F& a_f) { m_fn = a_f; }
  void fn(F&& a_f) { m_fn = std::move(a_f); }

private:
  F m_fn;
};

} // namespace detail

/// Runs \a a_f on \a a_ctx, from the event loop, after the current handler.
template <typename F>
void post(io_context& a_ctx, F&& a_f)
{
  using node_t = detail::post_node<std::decay_t<F>>;
  a_ctx.get_executor().post(::boost::capy::work_item(
    new node_t(std::decay_t<F>(std::forward<F>(a_f)))));
}

} // namespace eixx::transport

#else
#include <eixx/connect/transport/asio/transport.hpp>

namespace eixx::transport {

using io_context = ::asio::io_context;

/// Coroutine type of the connection layer.
template <typename T>
using task = ::asio::awaitable<T>;

/// One-shot timer type.
using timer_t = asio::backend::timer;

/// The transport backend of this build.
using backend_t = asio::backend;

/// Starts a coroutine on \a a_ctx. The coroutine is not waited for.
inline void spawn(io_context& a_ctx, task<void> a_task)
{
  ::asio::co_spawn(a_ctx, std::move(a_task), ::asio::detached);
}

/// Runs \a a_f on \a a_ctx, from the event loop.
template <typename F>
void post(io_context& a_ctx, F&& a_f)
{
  ::asio::post(a_ctx, std::forward<F>(a_f));
}

} // namespace eixx::transport

#endif
