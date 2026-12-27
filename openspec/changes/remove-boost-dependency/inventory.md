# Boost inventory (task 1.1)

Generated from: `grep -rn boost include src test` (line count below) plus the CMake files.

## Per file (count of lines mentioning boost)

| Count | File |
|---|---|
| 88 | include/eixx/connect/transport_otp_connection_tcp.hxx |
| 38 | src/server.hpp |
| 35 | include/eixx/connect/transport_otp_connection.hpp |
| 26 | include/eixx/connect/transport_otp_connection_tcp.hpp |
| 25 | include/eixx/util/async_queue.hpp |
| 24 | include/eixx/connect/transport_otp_connection.hxx |
| 14 | include/eixx/util/async_wait_timeout.hpp |
| 14 | include/eixx/connect/basic_otp_connection.hpp |
| 13 | test/test_async_queue.cpp |
| 13 | src/basic_otp_node_local.cpp |
| 10 | include/eixx/connect/basic_otp_node.hpp |
| 9 | include/eixx/util/timeout.hpp |
| 8 | include/eixx/connect/basic_otp_mailbox.hpp |
| 7 | include/eixx/marshal/endian.hpp |
| 6 | test/test_node.cpp |
| 6 | include/eixx/util/sync.hpp |
| 6 | include/eixx/util/common.hpp |
| 6 | include/eixx/connect/transport_otp_connection_uds.hpp |
| 6 | include/eixx/connect/basic_otp_node.hxx |
| 5 | include/eixx/alloc_pool_st.hpp |
| 4 | src/test_node.cpp |
| 3 | include/eixx/marshal/ref.hpp |
| 3 | include/eixx/alloc_pool.hpp |
| 2 | test/test_mailbox.cpp |
| 2 | test/test_eterm_refc.cpp |
| 2 | test/CMakeLists.txt |
| 2 | include/eixx/util/hashtable.hpp |
| 2 | include/eixx/marshal/pid.hpp |
| 2 | include/eixx/marshal/eterm_format.hxx |
| 2 | include/eixx/marshal/alloc_base.hpp |
| 2 | include/eixx/connect/basic_otp_mailbox.hxx |
| 1 | test/test_perf.cpp |
| 1 | test/test_eterm_pool.cpp |
| 1 | test/test_eterm_match.cpp |
| 1 | test/test_eterm_format.cpp |
| 1 | test/test_eterm_encode.cpp |
| 1 | test/test_eterm.cpp |
| 1 | src/am.cpp |
| 1 | include/eixx/util/atom_table.hpp |
| 1 | include/eixx/marshal/tuple.hpp |
| 1 | include/eixx/marshal/trace.hpp |
| 1 | include/eixx/marshal/port.hpp |
| 1 | include/eixx/marshal/map.hpp |
| 1 | include/eixx/marshal/list.hpp |
| 1 | include/eixx/marshal/eterm_match.hpp |
| 1 | include/eixx/marshal/eterm.hpp |
| 1 | include/eixx/marshal/atom.hpp |
| 1 | include/eixx/eixx.hpp |
| 1 | include/eixx/connect/basic_otp_mailbox_registry.hxx |
| 1 | include/eixx/connect/basic_otp_mailbox_registry.hpp |

## Includes

```
      7 #include <boost/test/unit_test.hpp>
      7 #include <boost/static_assert.hpp>
      6 #include <boost/asio.hpp>
      5 #include <boost/concept_check.hpp>
      5 #include <boost/assert.hpp>
      4 #include <boost/version.hpp>
      3 #include <boost/noncopyable.hpp>
      2 #include <boost/thread.hpp>
      2 #include <boost/test/included/unit_test.hpp>
      2 #include <boost/pool/pool_alloc.hpp>
      2 #include <boost/interprocess/detail/atomic.hpp>
      2 #include <boost/function.hpp>
      1 #include <boost/unordered_map.hpp>
      1 #include <boost/spirit/home/support/detail/endian.hpp>
      1 #include <boost/shared_ptr.hpp>
      1 //#include <boost/scope_exit.hpp>
      1 #include <boost/pool/detail/mutex.hpp>
      1 #include <boost/lockfree/queue.hpp>
      1 #include <boost/iterator/iterator_concepts.hpp>
      1 #include <boost/filesystem/path.hpp>
      1 #include <boost/endian/conversion.hpp>
      1 #include <boost/enable_shared_from_this.hpp>
      1 #include <boost/bind.hpp>
      1 #include <boost/asio/system_timer.hpp>
      1 #include <boost/asio/basic_deadline_timer.hpp>
      1 #include <boost/algorithm/string.hpp>
```

## Symbols

```
    118 boost::system::error_code
     39 boost::asio::io_service
     12 boost::asio::buffer
     11 boost::shared_ptr
     11 boost::asio::async_read
     10 boost::asio::transfer_at_least
      9 boost::asio::ip::tcp::resolver::iterator
      8 boost::function
      8 boost::asio::const_buffer
      6 boost::asio::error::operation_aborted
      6 boost::asio::async_write
      4 boost::property_tree::ptree
      4 boost::noncopyable
      4 boost::asio::placeholders::error
      4 boost::asio::local::stream_protocol::socket
      4 boost::asio::ip::tcp::socket
      4 boost::asio::ip::tcp::resolver
      3 boost::posix_time::ptime
      3 boost::pool_allocator
      3 boost::lock_guard
      3 boost::enable_shared_from_this
      3 boost::asio::ip::tcp::resolver::query
      3 boost::asio::ip::tcp::endpoint
      3 boost::asio::buffer_size
      2 boost::system::error_category
      2 boost::posix_time::pos_infin
      2 boost::fast_pool_allocator
      2 boost::asio::system_timer
      2 boost::asio::mutable_buffers_
      2 boost::asio::local::stream_protocol::endpoint
      2 boost::asio::error::timer_errors
      2 boost::asio::error::not_connected
      2 boost::asio::error::connection_aborted
      2 boost::asio::buffer_cast
      1 boost::variant
      1 boost::thread_group
      1 boost::system::errc::timed_out
      1 boost::system::errc::make_error_code
      1 boost::system::errc
      1 boost::spirit::detail
      1 boost::reinterpret_pointer_cast
      1 boost::recursive_mutex
      1 boost::posix_time::seconds
      1 boost::posix_time::not_a_date_time
      1 boost::posix_time::milliseconds
      1 boost::pool_alloc
      1 boost::mutex
      1 boost::lockfree::queue
      1 boost::lockfree::fixed_sized
      1 boost::lockfree::capacity
      1 boost::lockfree::allocator
      1 boost::interprocess::ipcdetail
      1 boost::interprocess::detail
      1 boost::iequals
      1 boost::filesystem::path
      1 boost::filesystem
      1 boost::endian
      1 boost::details::pool::null_mutex
      1 boost::detail
      1 boost::default_user_allocator_new_delete
      1 boost::asio::transfer_all
      1 boost::asio::socket_base::keep_alive
      1 boost::asio::posix
      1 boost::asio::local::stream_protocol::socket::non_blocking_io
      1 boost::asio::local::stream_protocol::acceptor::reuse_address
      1 boost::asio::local::stream_protocol::acceptor
      1 boost::asio::ip::tcp::socket::non_blocking_io
      1 boost::asio::ip::tcp::no_delay
      1 boost::asio::ip::tcp::acceptor::reuse_address
      1 boost::asio::ip::tcp::acceptor
      1 boost::asio::ip::tcp
      1 boost::asio::ip::port_type
      1 boost::asio::ip::host_name
      1 boost::asio::ip::address::from_string
      1 boost::asio::error::timeout
      1 boost::asio::error::host_not_found
      1 boost::asio::error::get_timer_category
      1 boost::asio::error::eof
      1 boost::asio::detail::consuming_buffers
      1 boost::asio::deadline_timer
      1 boost::asio::buffer_sequence_end
      1 boost::asio::buffer_sequence_begin
```
