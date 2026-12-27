# TCP ordering test blocked by missing DFLAG_UNLINK_ID (task 1.2)

`test/test_transport_order.cpp` connects eixx to an `erl` peer (OTP 27) and checks
that 1000 integers arrive in order. The test is written but not registered in
`test/CMakeLists.txt`, so `test-eterm` stays green.

Result: the peer rejects the connection with

    Connection attempt from node eixx_order@... rejected since it cannot handle ["UNLINK_ID"].

Cause: `DFLAG_UNLINK_ID` is commented out of `LOCAL_FLAGS` in
`include/eixx/connect/transport_otp_connection.hpp` (line 127). OTP 27 requires that
flag, so eixx cannot connect to an OTP 27 node at all. This predates the change.

Fix options (not applied; wire-protocol change):
1. Enable `DFLAG_UNLINK_ID` and handle the UNLINK_ID control message (type 35) in
   the receive path. Small in code, but a protocol change.
2. Keep the flag off and test against an OTP release that does not require it.

Log of the failing run: `tcp-ordering-attempt.log`.

## Resolved

The handshake now enables `DFLAG_UNLINK_ID` and answers UNLINK_ID with UNLINK_ID_ACK, following erl_interface's `eirecv.c`. The TCP ordering test passes against OTP 27 (`tcp-ordering-pass.log`).

## Flaky after the fix: resolved (test race, not the transport)

Symptom after the handshake fix: the ordering test passed some runs and failed others,
with the peer printing fewer than 1000 numbers, or no ORDER line.

Cause: the test started sending as soon as epmd listed the peer node name. The node name
appears in epmd before the `-eval` registers the receiver `eixx_order_test`, so messages
sent in that gap were dropped. The peer then either got `done` after a partial stream
(449 of 1000 was one run) or never got it and was killed by its 60-second timeout.
A single-message run failed the same way, which is what pointed to a startup race.

Evidence that the transport is not at fault: the eixx side logged 1001 sends and writes,
and every decoded write buffer was in order with `done` last.

Fix: the peer prints `READY` after it registers the receiver, and the test waits for that
line before connecting. The stop timer is armed after connect, with a 30-second fallback.

Result: 15 of 15 runs pass after the fix (5 in one batch, 10 in another), and the full
`test-eterm` and `test-connect` suites pass. Logs: `tcp-ordering-pass.log`.
