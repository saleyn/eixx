# Linking and monitoring mailboxes

eixx mailboxes can be linked and monitored the way Erlang processes are. This
guide explains the API, the messages a mailbox receives, and when those
messages take effect. The behavior described here is checked by
`test/test_links.cpp`.

## Concepts

- **Link** (`link`, `unlink`): two-way. If either side closes, the other side
  receives an `EXIT` message with the closing side's reason.
- **Monitor** (`monitor`, `demonitor`): one-way. The monitoring mailbox
  receives a `MONITOR_P_EXIT` message when the monitored mailbox closes. The
  message carries the monitor reference that `monitor` returned.
- **Exit signal** (`exit`): sends an `EXIT2` message to any pid. It does not
  require a link.

Unlike Erlang, a mailbox does not exit when a linked peer exits. The exit
signal is an ordinary message in the mailbox queue. The application decides
what to do with it.

## Example

```cpp
#include <eixx/alloc_std.hpp>   // Selects the allocator; include it first
#include <eixx/eixx.hpp>
#include <memory>

using namespace eixx;

void watch(otp_node& node, const epid& a_worker)
{
  otp_mailbox::pointer mbox(node.create_mailbox(atom("watcher")));

  auto l_ref = mbox->monitor(a_worker);   // one-way; keep the reference
  mbox->link(a_worker);                   // two-way

  while (transport_msg* m = mbox->receive()) {
    std::unique_ptr<transport_msg> l_msg(m);  // receive() gives ownership
    switch (l_msg->type()) {
      case eixx::transport_msg::EXIT:
        // Linked peer closed. l_msg->reason() is the closing reason.
        break;
      case eixx::transport_msg::MONITOR_P_EXIT:
        // The monitored mailbox closed. get_ref() identifies the monitor.
        break;
      default:
        break;
    }
  }
}
```

`eixx/alloc_std.hpp` selects `std::allocator`. To use a pool allocator, include
`eixx/alloc_pool.hpp` or `eixx/alloc_pool_st.hpp` (single-threaded) instead.

## Messages a mailbox receives

| Type               | Sent when                                  | Accessors                  |
|--------------------|--------------------------------------------|----------------------------|
| `EXIT`             | A linked mailbox closes                    | `sender_pid()`, `reason()` |
| `MONITOR_P_EXIT`   | A monitored mailbox closes                 | `get_ref()`, `reason()`    |
| `EXIT2`            | Another process calls `exit(pid, reason)`  | `sender_pid()`, `reason()` |

These messages reach the application through `receive()` and
`async_receive()`, in arrival order, like any other message.

The following are internal. The mailbox applies them and does not pass them
to the application:

- `LINK`, `UNLINK`: record or remove a link.
- `MONITOR_P`, `DEMONITOR_P`: record or remove a monitor.

## When a link or monitor takes effect

`link`, `unlink`, `monitor`, and `demonitor` send a control message to the
other mailbox. The other mailbox records that message when it consumes its
queue, that is, when its owner calls `receive()` or `async_receive()`, or when
it closes.

Closing a mailbox first applies all pending control messages in its queue,
then sends the exit signals. A link or monitor that was requested before the
peer closed is therefore honored, even if the peer never read its queue.

Requirements for the caller:

- `link` to a local pid that has no mailbox throws `err_no_process`, and no
  link is recorded.
- `link` to a remote node without a connection is documented to throw
  `err_connection` (see the `link` comment in `basic_otp_mailbox.hpp`).
- Linking a mailbox to its own pid does nothing.
- `monitor` returns an empty reference for the mailbox's own pid, and sets up
  nothing.

## Closing and exit reasons

A mailbox sends its exit signals when it is closed, either by `close(reason)`
or by its destructor. The destructor uses the reason `normal`. Linked
mailboxes receive `EXIT` with that reason, and monitoring mailboxes receive
`MONITOR_P_EXIT`. Each link or monitor is removed from the closing mailbox
once its exit signal is sent.

## Caveats

- **`demonitor` does not remove a message already in the queue.** If the
  monitored mailbox closed before `demonitor` was processed, its
  `MONITOR_P_EXIT` can still arrive. Check `get_ref()` against the references
  you still care about.
- **No trap-exit mode.** An `EXIT` or `EXIT2` never closes the mailbox that
  receives it. Decide in your code whether to close, restart, or ignore it.
- **Links are recorded on the receiving side.** Until the peer consumes its
  queue or closes, the peer does not yet know about the link. This does not
  lose exits, but it means the peer's own state is not updated immediately.
- **Messages from `receive()` are owned by the caller.** Delete them, or wrap
  them in a smart pointer as shown above.
