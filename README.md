![Banner](https://github.com/saleyn/eixx/blob/master/assets/eixx-banner.png?raw=true)

## eixx - Erlang C++ Interface Library ##

`eixx` library provides a set of classes for convenient marshaling
of Erlang terms between processes as well as connecting to other
distributed Erlang nodes from a C++ application.

The marshaling classes are built on top of ei library included in
http://www.erlang.org/doc/apps/erl_interface.

The library consists of two separate parts:
  - Term marshaling (included by eterm.hpp or eixx.hpp).
  - Distributed node connectivity (included by connect.hpp or eixx.hpp)

The term marshaling part of the library has following features:
  - Encoding/decoding of nested terms using a single function call
    (eterm::encode() and eterm::eterm() constructor).
  - Global atom table for fast manipulation of atoms.
  - Ability to provide custom memory allocators.
  - Use of reference-counted smart pointers for complex terms and
    by-value copied simple terms (e.i. integers, doubles, bool, atoms).

If you are simply doing term marshalling only the eterm.hpp header along
with one of the alloc headers is needed. This allows for header-only
usage of the marshalling capabilities.

The connectivity library implements a richer set of features than
what's available in erl_interface - it fully supports process
linking and monitoring.  The library is fully asynchronous and allows
handling many connections and mailboxes in one OS thread.
See [Linking and Monitoring](docs/linking-and-monitoring.md) for how
to link and monitor mailboxes.

The library depends on standalone Asio (http://think-async.com/Asio), which
CMake fetches for the default `asio` transport, and on erl_interface, which is
part of the www.erlang.org distribution. It does not use Boost.

### Transport backend

The connection layer runs on a transport backend selected at configure time
with `EIXX_TRANSPORT`. The default, `asio`, fetches standalone Asio.
`TOOLCHAIN` (`gcc` or `clang`) and `CMAKE_BUILD_TYPE` are required; `make
bootstrap toolchain=... build=...` passes them for you:

    cmake -S . -B build -DTOOLCHAIN=gcc -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DEIXX_TRANSPORT=asio
    cmake --build build

To use another Asio release, set its tag, which must be 1.13.0 or later:

    cmake -S . -B build -DTOOLCHAIN=gcc -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DEIXX_TRANSPORT=asio \
      -DEIXX_ASIO_TAG=asio-1-36-0

`corosio` fetches Corosio and Capy at pinned commits and configures without
Asio. The whole library and its tests build and pass with it, including the
TCP and UDS connections to Erlang nodes. Its node API takes a
`boost::corosio::io_context`, not `asio::io_context`. Other values are rejected
at configure time.

Requirements:

* C++26 language mode (`-std=c++26`)
* GCC 14 or later, or Clang 17 or later. Older releases are rejected at
  configure time with a message naming these versions.
* CMake 3.31 or later. Earlier CMake releases do not know the C++26 flags.
  CMake 4.x also rejects the project's `cmake_minimum_required(VERSION 3.1.0)`
  until that is raised. As a workaround, pass
  `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` to `cmake`, or
  `CMAKE_POLICY_VERSION_MINIMUM=3.5` to `make bootstrap`.
* Erlang/OTP with erl_interface (`erl_interface`/`ei.h`) and OpenSSL.
* Standalone Asio 1.13.0 or later. CMake fetches it (tag `EIXX_ASIO_TAG`,
  default `asio-1-36-0`); configure fails for older tags.
* Catch2 v3 for the tests. CMake fetches it (`EIXX_CATCH2_TAG`, default `v3.16.1`).
* Boost is not required.

### Downloading ###

Repository location: http://github.com/saleyn/eixx

    $ git clone git@github.com:saleyn/eixx.git

### Building ###

If you need to customize the installation prefix, create a file called
`.cmake-args.${HOSTNAME}`. Alternatively if you are doing multi-host build with
identical configuration, create a file call `.cmake-args`. E.g.:

There are three sets of variables present in this file:

1. Build and install locations.

   * `DIR:BUILD=...`   - Build directory
   * `DIR:INSTALL=...` - Install directory

   They may contain macros:

      * `@PROJECT@`   - name of current project (from CMakeList.txt)
      * `@VERSION@`   - project version number  (from CMakeList.txt)
      * `@BUILD@`     - build type (from command line)
      * `${...}`      - environment variable

2. `ENV:VAR=...`     - Environment var set before running cmake

3. `VAR=...`         - Variable passed to cmake with -D prefix

Example:
```
$ cat > .cmake-args.${HOSTNAME}
DIR:BUILD=/tmp/@PROJECT@/build
DIR:INSTALL=/opt/pkt/@PROJECT@/@VERSION@
PKG_ROOT_DIR=/opt/pkg
```
* Run:
```
$ make bootstrap [toolchain=gcc|clang]  [build=Debug|Release] \
                 [generator=make|ninja] [prefix=/usr/local] [verbose=true]
$ make [verbose=true]
$ make install      # Default install path is /usr/local
```
There is a slight difference between installing release and debug builds. The release
build installer also tries to install a "debug version" of eixx (`libeixx_d.so`) that
must be build using build type `"debug"`.  So for a release build do:
```
$ make bootstrap build=debug
$ make src/libeixx_d.so
$ make rebootstrap build=release
$ make
$ make install
```
After running `make bootstrap` two local links are created `build` and `inst`
pointing to build and installation directories.

* To do a full cleanup of the current build and rerun bootstrap with
previously chosen options, do:
```
$ make distclean
$ make rebootstrap [toolchain=gcc|clang]  [build=Debug|Release]
```
Note that the `rebootstrap` command remembers previous bootstrap options, but
if you give it arguments they will override the old ones.

### Author ###

Serge Aleynikov <saleyn at gmail dot com>

### LICENSE ###

Apache Public License v2.0

### Example ###

Manipulating Erlang terms is quite simple:
```cpp
eterm i = 10;
eterm s = "abc";
eterm a = atom("ok");
eterm t = {20.0, i, s, a};  // Constructs a tuple
eterm e = list{};           // Constructs an empty list
eterm l = list{i, 100.0, s, {a, 30}, list{}};   // Constructs a list
```
A convenient eterm::format() function implements an expression parser:

```cpp
eterm t1 = eterm::format("{ok, 10}");
eterm t2 = eterm::format("[1, 2, ok, [{one, 10}, {two, 20}]]");
eterm t3 = eterm::format("A::int()");            // t3 is a variable that can be matched
```

Pattern matching is done by constructing a pattern, and matching a term
against it. If varbind is provided, it'll store the values of all matched variables:

```cpp
static const eterm s_pattern = eterm::format("{ok, A::string()}");

eterm value = {atom("ok"), "abc"};

varbind binding;

if (value.match(s_pattern, &binding))
    std::cout << "Value of variable A: " << binding["A"]->to_string() << std::endl;
```
Erlang terms manipulation is pretty efficient. Creation/copying times of polymorphic
eterm's are shown below (project compiled in the `release` mode):
```
$ build/test/test-perf
                       1000000 iterations
                       Integer | latency:     6ns, speed: 150015001/s
                        Double | latency:     3ns, speed: 300030003/s
                          Bool | latency:     3ns, speed: 300030003/s
                        String | latency:    56ns, speed:  17646955/s
                         Atom1 | latency:    33ns, speed:  30000300/s
                         Atom2 | latency:    36ns, speed:  27272479/s
                       Binary1 | latency:    46ns, speed:  21428877/s
                       Binary2 | latency:     6ns, speed: 150015001/s
                        Tuple1 | latency:    73ns, speed:  13636239/s
                        Tuple2 | latency:    20ns, speed:  50000000/s
                         List1 | latency:    73ns, speed:  13636239/s
                         List2 | latency:    23ns, speed:  42857755/s
                   Apply speed | latency:  1190ns, speed:    840336/s
            Apply/Create speed | latency:   966ns, speed:   1034482/s
 Nested lists/tuples (1) speed | latency:   566ns, speed:   1764695/s
 Nested lists/tuples (2) speed | latency:   466ns, speed:   2142887/s
      Simple pattern match (1) | latency:    33ns, speed:  30003000/s
      Nested pattern match (2) | latency:   333ns, speed:   2999940/s
```
The last four tests illustrate various ways of creating nested terms with tuples,
lists and other types. The other tests illustrate creation times of primitive
eterm types.

Aside from providing functionality that allows to manipulate Erlang terms, this
library implements Erlang distributed transport that allows a C++ program to connect
to an Erlang node, exchange messages, make RPC calls, and receive I/O requests.
Here's an example use of the eixx library:

```cpp
#include <eixx/alloc_std.hpp>   // Selects the allocator; include it first
#include <eixx/eixx.hpp>
#include <chrono>
#include <iostream>

using namespace eixx;

// Return true to keep receiving, or false to stop.
bool on_message(otp_mailbox& a_mbox, transport_msg*& a_msg) {
  // On timeout there is no message
  if (!a_msg) {
    std::cout << "Mailbox " << a_mbox.self() << " timeout" << std::endl;
    return true;
  }

  // The library frees the message when this handler returns.
  std::cout << "Main mailbox got a distributed transport message:\n  "
            << *a_msg << std::endl;

  // Compile the following pattern into the corresponding abstract tree.
  // The expression must be a valid Erlang term
  static const eterm s_pattern = eterm::format("{From, {command, Cmd}}");

  varbind binding;

  // Pattern match the message and bind From and Cmd variables
  if (a_msg->msg().match(s_pattern, &binding)) {
    const eterm* cmd = binding["Cmd"];
    std::cout << "Got a command " << *cmd << std::endl;
    // Process command, e.g.:
    // process_command(binding["From"]->to_pid(), *cmd);
  }

  return true;
}

void on_connect(otp_connection* a_con, const std::string& a_error) {
  if (!a_error.empty()) {
    std::cout << a_error << std::endl;
    return;
  }

  // Illustrate creation of Erlang terms.
  eterm t1 = eterm::format("{ok, ~i}", 10);
  eterm t2 = tuple::make(10, 1.0, atom("test"), "abc");
  eterm t3("This is a string");
  eterm t4(tuple::make(t1, t2, t3));

  otp_node*    node = a_con->node();
  otp_mailbox* mbox = node->get_mailbox(atom("main"));

  // Send a message: {{ok, 10}, {10, 1.0, 'test', "abc"}, "This is a string"}
  // to an Erlang process named 'test' running
  // on node "abc@myhost"

  node->send(mbox->self(), a_con->remote_nodename(), atom("test"), t4);
}

int main() {
  eixx::transport::io_context io;

  otp_node node(io, "a@myhost");

  otp_mailbox::pointer mbox(node.create_mailbox(atom("main")));

  node.connect(&on_connect, atom("abc@myhost"));

  // Asynchronously receive messages (-1 = no limit on their number), with a
  // deadline of 10s for each:
  mbox->async_receive(&on_message, std::chrono::seconds(10), -1);

  node.run();
}
```

### Testing distributed transport ###

Build the project and run the tests:

    $ make
    $ make test

The test programs can also be run directly, e.g. `build/test/test-eterm`.

Test distributed transport. In this example we assume the host name of "fc12".
Both nodes must use the same cookie (use the `-c` option of `test-node` to
override the default one):

    [Shell A]$ erl -sname abc
    (abc@fc12)1> register(test, self()).

    [Shell B]$ build/src/test-node -n a@fc12 -r abc@fc12
    Server time: 06:55:45.348984
    Sending DONE message
    I/O request from server: <<"This is a test string">>
    I/O request from server: <<"DONE">>
    Disconnected from remote node abc@fc12

On connecting, the `on_connect()` handler in `test_node.cpp` issues these calls
to the abc@fc12 node:

  - An rpc call of `erlang:now()`. The reply is delivered to the 'main' mailbox,
    which prints the server time.
  - An rpc cast of `io:put_chars("This is a test string")`. The cast selects the
    local mailbox called 'io_server' as the group leader, so the I/O output is
    sent to that mailbox.

The program exits when the 'io_server' mailbox receives the "DONE" string.
