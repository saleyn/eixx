# Migration notes: Boost removal (task 3.4)

Each public type change in D2 and the related changes, with a before and after
example. The examples are in `migration-examples/examples.cpp`, which compiles
against the new headers (`g++ -std=gnu++26 -fsyntax-only`, container GCC 14).

## Error codes

| Before | After |
|---|---|
| `boost::system::error_code` in handlers and callbacks | `std::error_code` |
| `ec == boost::asio::error::operation_aborted` | `ec == std::errc::operation_canceled` |
| `ec == boost::asio::error::not_connected` | `ec == std::errc::not_connected` |
| `ec == boost::asio::error::connection_aborted` | `ec == std::errc::connection_aborted` |
| `ec == boost::asio::error::eof` | `ec == eixx::util::eixx_error::eof` |

The mapping is `eixx::util::to_std_error` in `include/eixx/util/error.hpp`.
Asio codes outside this list have no standard equivalent and are reported
in the system category with their numeric value.

## Callbacks

Before:
```cpp
node.on_disconnect = [](otp_node&, const otp_connection&, atom,
                        const boost::system::error_code&) {};
```
After:
```cpp
node.on_disconnect = [](otp_node&, const otp_connection&, atom,
                        const std::error_code&) {};
```
`basic_otp_node::on_disconnect` is `std::function`, not `boost::function`.

`async_queue::async_dequeue` handlers take `const std::error_code&`.
Mailbox receive and match handlers take `const std::error_code&` too.

## Pointers

| Before | After |
|---|---|
| `boost::shared_ptr<T>` | `std::shared_ptr<T>` |
| `boost::enable_shared_from_this<T>` | `std::enable_shared_from_this<T>` |
| `boost::function<F>` | `std::function<F>` |

The affected types are `basic_otp_mailbox::pointer`, the connection `pointer`
typedefs, and the node callbacks.

## Allocator

Before: `eixx::allocator_t` was `boost::fast_pool_allocator<char>` (or the
single-threaded variant in `alloc_pool_st.hpp`).

After: `eixx::allocator_t` is `eixx::pmr_pool_allocator<char, true>` (or
`<char, false>` in `alloc_pool_st.hpp`). Code that names the Boost type must
use the eixx name instead. Behavior differs in one way: the pool is one static
resource per variant, and its memory is released at process exit (see
`alloc_pmr.hpp`).

## Removed

- `async_wait_timeout.hpp` (`boost::deadline_timer_ex`) and `timeout.hpp`
  (`boost::asio::error::timer_errors`) had no callers and were deleted.
- `async_queue` allocator argument: still accepted, but unused. The queue
  allocates through a default-constructed `Alloc` (see `lockfree_queue.hpp`).
- The node constructors and `create_mailbox` took `boost::asio::io_service`.
  They take `::asio::io_context` now, and `node.io_service()` is `node.io_context()`.
  The example is `example_node_io_context` in `migration-examples/examples.cpp`.
