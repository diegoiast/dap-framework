#include <filesystem>
#include <fstream>

#include "session.h"

namespace {

std::string readRecording(const std::filesystem::path &name) {
    auto file = std::ifstream(name, std::ios::binary);
    auto bytes = std::string();
    auto line = std::string();
    while (std::getline(file, line)) {
        bytes += "Content-Length: " + std::to_string(line.size()) + "\r\n\r\n" + line;
    }
    return bytes;
}

// The session sends the same requests in the same order, so the recorded responses match
void replay(const std::string &bytes, std::size_t chunk) {
    auto client = dap::Client([](std::string_view) {});
    auto session = DebugSession(client, "debuggee", "debuggee.cpp");
    session.start();
    for (auto i = std::size_t(0); i < bytes.size(); i += chunk) {
        client.receive(std::string_view(bytes).substr(i, chunk));
    }
    session.check();
}

} // namespace

TEST(recordings) {
    auto count = 0;
    for (const auto &entry : std::filesystem::directory_iterator(RECORDINGS)) {
        std::cout << entry.path().filename().string() << "\n";
        auto bytes = readRecording(entry.path());
        replay(bytes, bytes.size());
        replay(bytes, 7);
        count++;
    }
    CHECK(count >= 2);
}

TEST_MAIN()
