// Migration examples for the Boost removal (D2). Each function shows the
// new form; the comment above it shows the old form. Compiled by task 3.4.
#include <eixx/alloc_pool.hpp>
#include <eixx/eixx.hpp>
#include <memory>
#include <system_error>
#include <functional>
#include <type_traits>
#include <eixx/util/async_queue.hpp>
#include <eixx/connect/basic_otp_node.hpp>
#include <eixx/connect/basic_otp_mailbox.hpp>

using namespace eixx;

// Before: [](int& v, const boost::system::error_code& ec) { ... }
// Handler type of async_queue::async_dequeue.
inline void example_async_handler(util::async_queue<int>& q)
{
  q.async_dequeue(
    [](int& /*v*/, const std::error_code& ec) {
      return !ec;
    },
    std::chrono::milliseconds(1000));
}

// Before: ec == boost::asio::error::operation_aborted
// After:  std::errc::operation_canceled; other mappings are listed in
//         include/eixx/util/error.hpp.
inline bool example_cancel_check(const std::error_code& ec)
{
  return ec == std::errc::operation_canceled;
}

// Before: boost::shared_ptr<otp_mailbox> g_main;
// After:  std::shared_ptr
inline std::shared_ptr<connect::basic_otp_mailbox<allocator_t, detail::recursive_mutex>>
example_mailbox_pointer()
{
  return nullptr;
}

// Before: node.on_disconnect = [](...) { } where the last argument was
// const boost::system::error_code&. After: std::error_code.
inline void example_on_disconnect(otp_node& a_node)
{
  a_node.on_disconnect = [](otp_node&, const otp_connection&, atom,
                            const std::error_code&) {};
}

// Before: eixx::allocator_t was boost::fast_pool_allocator<char, ...>.
// After:  eixx::pmr_pool_allocator<char, true> (see alloc_pool.hpp).
static_assert(std::is_same_v<allocator_t, pmr_pool_allocator<char, true>>);

// Before: otp_node node(io, "eixx@localhost", false) where io was a
// boost::asio::io_service, and node.io_service() returned it.
// After:  the same call with ::asio::io_context, and node.io_context().
inline void example_node_io_context(::asio::io_context& a_io)
{
  otp_node node(a_io, "eixx@localhost", "secret");
  ::asio::io_context& l_io = node.io_context();
  (void)l_io;
}
