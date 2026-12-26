# Guide

## Starting a session

The order is important:

1. Send `InitializeRequest`. The response has the `Capabilities` of the adapter.
2. Send `LaunchRequest`. **Do not wait for its response**, gdb sends it only after step 4.
3. Wait for `InitializedEvent`, and send a `SetBreakpointsRequest` for each file.
4. Send `ConfigurationDoneRequest`. The program starts.

```cpp
client.on<dap::InitializedEvent>([&](const auto &) {
    client.send(dap::SetBreakpointsRequest{.source = {.path = file}, .breakpoints = {{.line = 12}}});
    client.send(dap::ConfigurationDoneRequest{});
});
client.send(dap::InitializeRequest{.adapterID = "gdb"}, [&](const auto &result) {
    if (result) {
        client.send(dap::LaunchRequest{{{"program", program}, {"cwd", directory}}});
    }
});
```

The arguments of `LaunchRequest` are JSON, and are sent as is, since each adapter has its own. They
can come from a configuration file, without changing code.

When there is a `TerminatedEvent`, send `DisconnectRequest`. The adapter exits, and then call
`close()`.

## Things to know about adapters

- Use a feature only if the `Capabilities` have it, and never by the name of the adapter.
- A breakpoint with `verified == false` may never stop, for example if the program has no debug
  information. Show it to the user. A `BreakpointEvent` tells if it changes later.
- A `StackFrame` may have no `source`, for example in system libraries.
- `StoppedEvent::reason` and similar fields can have values which are not in the specification.
- Lines and columns start at 1.

## Errors

The handler of `send()` gets a `Result`, which has the response or an `Error`:

| `Error::Kind` | Meaning |
| --- | --- |
| `Rejected` | The adapter refused. `message` is its explanation |
| `InvalidResponse` | The response is missing something, or has a wrong type |
| `Closed` | The session ended before there was a response |

The handler is called exactly once. There are no timeouts, as the library has no clock. If an
adapter hangs, stop its process and call `close()`.

A message which cannot be understood is skipped, and `onProtocolError()` is called. Text which is
not a message goes to `onText()`. It is worth showing it when a session does not start, as it may be
the reason.

## Threads and handlers

There are no locks: use a client from one thread. Handlers are called from `receive()` and
`close()`, or from `send()` if the session is already closed. A handler may call any method of the
client, but must not delete it. An exception which a handler throws goes to the caller of
`receive()`.

## With Qt

`QProcess` does all the work, so `dap::process` is not needed:

```cpp
auto client = dap::Client([&](std::string_view bytes) {
    process.write(bytes.data(), qint64(bytes.size()));
});
QObject::connect(&process, &QProcess::readyReadStandardOutput, [&] {
    auto bytes = process.readAllStandardOutput();
    client.receive({bytes.constData(), std::size_t(bytes.size())});
});
QObject::connect(&process, &QProcess::finished, [&] { client.close(); });
```

Do not merge the standard error into the output (`QProcess::MergedChannels`), as it can break
messages in the middle.

## Without a framework

```cpp
#include "dap/process.h"

auto process = dap::Process();
auto client = dap::Client([&](std::string_view bytes) { process.write(bytes); });
if (auto error = process.start({.command = {"gdb", "-q", "-i", "dap"}})) {
    std::cerr << error.message() << "\n";
}
while (process.poll(client, std::chrono::seconds(1))) {
}
```

## More of the protocol

`sendRaw()` sends a request which has no type here, and `onOtherEvent()` gets the events which have
no handler. Both use JSON:

```cpp
client.sendRaw("modules", {{"startModule", 0}}, [](const dap::Result<dap::json> &result) { ... });
```

An adapter can also send requests, for example `runInTerminal`. These are rejected, unless there is
a handler. It must call `respond()` or `reject()`, now or later:

```cpp
client.onRequest("runInTerminal", [&](const dap::AdapterRequest &request) {
    client.respond(request, {{"processId", startInTerminal(request.arguments)}});
});
```

To add a type:

1. Add the struct to `dap/types.h`, and its name to `DAP_FOR_EACH_TYPE`.
2. Add its list of fields to `dap/types.cpp`. Use `mandatory()` only if the message is useless
   without the field.
3. Add it to `test/types_test.cpp`.

## Recordings

`test/recordings` has what real adapters sent in a session, one message in each line. The test
`recording_test` repeats these sessions without the adapters. To add one:

```
DAP_RECORD=new.jsonl build/test/live_test gdb -q -i dap
```

It contains paths of your computer. Replace them before adding the file.
