// Runs a program until a breakpoint, prints the stack and the variables, and continues.
//
//     dap-debug my-program my-file.cpp 12 gdb -q -i dap
//     dap-debug my-program my-file.cpp 12 lldb-dap

#include <filesystem>
#include <iostream>

#include "dap/client.h"
#include "dap/process.h"

namespace {

void printVariables(dap::Client &client, const dap::Scope &scope) {
    client.send(dap::VariablesRequest{.variablesReference = scope.variablesReference},
                [name = scope.name](const auto &result) {
                    if (!result) {
                        return;
                    }
                    std::cout << name << ":\n";
                    for (const auto &variable : result->variables) {
                        std::cout << "    " << variable.name << " = " << variable.value << "\n";
                    }
                });
}

// Prints the stack and the variables of the first frame, and continues
void inspect(dap::Client &client, dap::Integer threadId) {
    client.send(dap::StackTraceRequest{.threadId = threadId}, [&, threadId](const auto &result) {
        if (!result || result->stackFrames.empty()) {
            client.send(dap::ContinueRequest{.threadId = threadId});
            return;
        }
        for (const auto &frame : result->stackFrames) {
            std::cout << "    " << frame.name << ", line " << frame.line << "\n";
        }
        auto frameId = result->stackFrames.front().id;
        client.send(dap::ScopesRequest{.frameId = frameId}, [&, threadId](const auto &result) {
            for (const auto &scope : result ? result->scopes : std::vector<dap::Scope>()) {
                if (scope.name != "Registers" && scope.name != "Globals") {
                    printVariables(client, scope);
                }
            }
            client.send(dap::ContinueRequest{.threadId = threadId});
        });
    });
}

} // namespace

int main(int argc, char **argv) {
    if (argc < 5) {
        std::cerr << "Usage: dap-debug <program> <source file> <line> <adapter> [arguments]\n";
        return 1;
    }
    auto program = std::filesystem::absolute(argv[1]).string();
    auto source = std::filesystem::absolute(argv[2]).string();
    auto line = std::stoi(argv[3]);

    auto process = dap::Process();
    auto client = dap::Client([&](std::string_view bytes) { process.write(bytes); });

    // The first error ends the session
    auto failed = false;
    auto check = [&](const auto &result) {
        if (!result && !failed) {
            std::cerr << result.error().message << "\n";
            failed = true;
            client.send(dap::DisconnectRequest{});
        }
    };

    process.onErrorOutput([](const std::string &text) { std::cerr << text; });
    client.onText([](const std::string &text) { std::cerr << text; });
    client.on<dap::OutputEvent>([](const auto &event) { std::cout << event.output; });

    // The order is important. Some adapters answer "launch" only after "configurationDone", so
    // wait for the event and not for the response.
    client.on<dap::InitializedEvent>([&](const auto &) {
        client.send(
            dap::SetBreakpointsRequest{.source = {.path = source}, .breakpoints = {{.line = line}}},
            check);
        client.send(dap::ConfigurationDoneRequest{}, check);
    });
    client.on<dap::StoppedEvent>([&](const auto &event) {
        std::cout << "Stopped: " << event.reason << "\n";
        inspect(client, event.threadId.value_or(0));
    });
    client.on<dap::ExitedEvent>(
        [](const auto &event) { std::cout << "Exit code: " << event.exitCode << "\n"; });
    client.on<dap::TerminatedEvent>([&](const auto &) { client.send(dap::DisconnectRequest{}); });

    if (auto error = process.start({.command = {argv + 4, argv + argc}})) {
        std::cerr << "Cannot start " << argv[4] << ": " << error.message() << "\n";
        return 1;
    }
    client.send(dap::InitializeRequest{.clientName = "dap-debug", .adapterID = "dap-debug"},
                [&](const auto &result) {
                    check(result);
                    if (result) {
                        client.send(dap::LaunchRequest{{{"program", program}}}, check);
                    }
                });

    while (process.poll(client, std::chrono::seconds(1))) {
    }
    process.stop();
    return failed ? 1 : 0;
}
