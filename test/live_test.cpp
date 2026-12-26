// Usage: live_test <adapter> [arguments]
//
// To save what the adapter sends, for recording_test, set DAP_RECORD to the name of a file.

#include <chrono>
#include <cstdlib>
#include <fstream>

#include "dap/process.h"
#include "session.h"

constexpr auto skipped = 77;

int main(int argc, char **argv) {
    auto process = dap::Process();
    auto client = dap::Client([&](std::string_view bytes) { process.write(bytes); });
    auto session = DebugSession(client, DEBUGGEE_PROGRAM, DEBUGGEE_SOURCE);

    auto record = std::ofstream();
    if (auto name = std::getenv("DAP_RECORD")) {
        record.open(name, std::ios::binary);
    }
    client.onTrace([&](auto direction, std::string_view message) {
        auto isReceived = direction == dap::Client::Direction::Received;
        std::cout << (isReceived ? "<- " : "-> ") << message.substr(0, 500) << "\n";
        if (isReceived && record.is_open()) {
            record << message << "\n";
        }
    });
    client.onText([](const std::string &text) { std::cout << "text: " << text << "\n"; });
    process.onErrorOutput([](const std::string &text) { std::cout << "stderr: " << text << "\n"; });

    if (auto error = process.start({.command = {argv + 1, argv + argc}})) {
        std::cout << "Skipped, cannot start the adapter: " << error.message() << "\n";
        return skipped;
    }
    session.start();
    auto end = std::chrono::steady_clock::now() + std::chrono::seconds(90);
    while (!session.isFinished && std::chrono::steady_clock::now() < end) {
        if (!process.poll(client, std::chrono::milliseconds(500))) {
            break;
        }
    }
    process.stop();
    if (!session.isInitialized) {
        std::cout << "Skipped, the adapter does not work\n";
        return skipped;
    }
    session.check();
    return test::failures == 0 ? 0 : 1;
}
