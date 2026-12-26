# dap-framework

A C++20 library for talking to debuggers, using the
[Debug Adapter Protocol](https://microsoft.github.io/debug-adapter-protocol/) (DAP). It is the
client side: the part which an IDE or an editor needs to use gdb, lldb and others.

- Standard C++. The only dependency is [nlohmann/json](https://github.com/nlohmann/json), which
  is bundled.
- Messages are structs, not raw JSON.
- No threads and no I/O: bytes in, bytes out. It fits in any event loop.
- Every request gets exactly one answer, also when the debugger crashes.

It was tested with gdb 16.2 and `lldb-dap` 22.1.7, on Windows.

## Example

```cpp
#include "dap/client.h"

auto client = dap::Client([&](std::string_view bytes) { /* write to the adapter */ });

client.on<dap::StoppedEvent>([&](const dap::StoppedEvent &event) {
    client.send(dap::StackTraceRequest{.threadId = event.threadId.value_or(0)},
                [](const dap::Result<dap::StackTraceResponse> &result) {
                    if (!result) {
                        std::cerr << result.error().message << "\n";
                        return;
                    }
                    for (const auto &frame : result->stackFrames) {
                        std::cout << frame.name << ", line " << frame.line << "\n";
                    }
                });
});

client.receive(bytes); // when the adapter has output
client.close();        // when the adapter exits
```

[examples/debug.cpp](examples/debug.cpp) is a full session: it stops on a breakpoint, and prints
the stack and the variables. The [guide](docs/guide.md) explains the rest.

## Using it

```cmake
add_subdirectory(dap-framework)
target_link_libraries(my-program PRIVATE dap::dap)
```

If the target `nlohmann_json::nlohmann_json` already exists, it is used instead of the bundled
copy.

| Target | Contents |
| --- | --- |
| `dap::dap` | The client |
| `dap::process` | Optional: starts an adapter, using the bundled [reproc](https://github.com/DaanDeMeyer/reproc) |

| Option | Default | |
| --- | --- | --- |
| `DAP_BUILD_PROCESS` | `OFF` | Build `dap::process` |
| `DAP_BUILD_EXAMPLES` | `OFF` | Build the examples, and `dap::process` |
| `DAP_BUILD_TESTS` | `OFF` | Build the tests, and `dap::process` |
| `DAP_SANITIZE` | `OFF` | Use the address and undefined behavior sanitizers (GCC and Clang) |

## Building and testing

```
cmake -S . -B build -DDAP_BUILD_TESTS=ON -DDAP_BUILD_EXAMPLES=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

With Visual Studio, add `--config Debug` to the second command, and `-C Debug` to the third.

The `live_*` tests debug a small program using the gdb and `lldb-dap` which are in `PATH`. To use
others, set `DAP_GDB` and `DAP_LLDB`. gdb needs version 14 or newer, built with Python. A test is
skipped if its adapter does not start. gdb is not tested with Visual Studio, as it cannot read the
debug information of its programs.

## License

MIT, see [LICENSE](LICENSE). Bundled software is listed in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
