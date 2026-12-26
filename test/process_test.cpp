// The adapter in this test is this program itself, when it has arguments

#include "dap/process.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <thread>

#include "dap/client.h"
#include "test.h"

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

using dap::json;
using namespace std::chrono_literals;

namespace {

std::string self;

void adapterWrite(const json &message) {
    auto text = message.dump();
    std::cout << "Content-Length: " << text.size() << "\r\n\r\n" << text << std::flush;
}

int runAdapter(const std::string &mode) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    if (mode == "exit") {
        return 5;
    }
    std::cout << "Running from kit...\n" << std::flush;
    std::cerr << "a warning" << std::flush;

    auto reader = dap::MessageReader();
    auto byte = char();
    while (std::cin.get(byte)) {
        reader.append({&byte, 1});
        auto text = reader.next();
        if (!text) {
            continue;
        }
        auto request = json::parse(*text);
        if (mode == "crash") {
            return 5;
        }
        if (mode == "hang") {
            std::this_thread::sleep_for(60s);
        }
        auto variable = std::getenv("DAP_TEST");
        auto body = json{{"directory", std::filesystem::current_path().filename().string()},
                         {"variable", variable ? variable : ""},
                         {"size", text->size()}};
        adapterWrite({{"seq", 1},
                      {"type", "response"},
                      {"request_seq", request["seq"]},
                      {"command", request["command"]},
                      {"success", true},
                      {"body", body}});
        if (request["command"] == "disconnect") {
            return 7;
        }
    }
    return 0;
}

// Polls until the adapter ends, or 20 seconds
bool pollUntilTheEnd(dap::Process &process, dap::Client &client) {
    auto end = std::chrono::steady_clock::now() + 20s;
    while (std::chrono::steady_clock::now() < end) {
        if (!process.poll(client, 200ms)) {
            return true;
        }
    }
    return false;
}

} // namespace

TEST(aWholeSession) {
    auto directory = std::filesystem::temp_directory_path() / "dap framework test";
    std::filesystem::create_directories(directory);

    auto process = dap::Process();
    auto client = dap::Client([&](std::string_view bytes) { process.write(bytes); });
    auto text = std::string();
    auto errorOutput = std::string();
    auto body = json();
    client.onText([&](const std::string &skipped) { text += skipped; });
    process.onErrorOutput([&](const std::string &output) { errorOutput += output; });

    CHECK(!process.start({.command = {self, "normal"},
                          .directory = directory.string(),
                          .environment = {{"DAP_TEST", "a b"}}}));
    client.sendRaw("test", {}, [&](const auto &result) {
        body = *result;
        client.send(dap::DisconnectRequest{});
    });
    CHECK(pollUntilTheEnd(process, client));
    CHECK(client.isClosed());
    CHECK_EQUAL(process.stop(), 7);
    CHECK_EQUAL(body["directory"], "dap framework test");
    CHECK_EQUAL(body["variable"], "a b");
    CHECK_EQUAL(text, "Running from kit...\n");
    CHECK_EQUAL(errorOutput, "a warning");
    std::filesystem::remove(directory);
}

TEST(bigMessages) {
    auto process = dap::Process();
    auto client = dap::Client([&](std::string_view bytes) { process.write(bytes); });
    auto size = 0;
    CHECK(!process.start({.command = {self, "normal"}}));
    client.sendRaw("test", {{"text", std::string(300000, 'x')}}, [&](const auto &result) {
        size = (*result)["size"];
        client.send(dap::DisconnectRequest{});
    });
    CHECK(pollUntilTheEnd(process, client));
    CHECK(size > 300000);
}

TEST(pollReturnsAfterTheTimeout) {
    auto process = dap::Process();
    auto client = dap::Client([&](std::string_view bytes) { process.write(bytes); });
    CHECK(!process.start({.command = {self, "normal"}}));
    auto start = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - start < 500ms) {
        CHECK(process.poll(client, 50ms));
    }
    CHECK(!client.isClosed());
}

TEST(aProgramWhichDoesNotExist) {
    auto process = dap::Process();
    CHECK(process.start({.command = {"this-program-does-not-exist"}}));
    CHECK(dap::Process().start({}));
}

TEST(aCrashAnswersTheRequests) {
    auto process = dap::Process();
    auto client = dap::Client([&](std::string_view bytes) { process.write(bytes); });
    CHECK(!process.start({.command = {self, "crash"}}));
    auto isClosed = false;
    client.send(dap::ThreadsRequest{}, [&](const auto &result) {
        isClosed = !result && result.error().kind == dap::Error::Kind::Closed;
    });
    CHECK(pollUntilTheEnd(process, client));
    CHECK(isClosed);
    CHECK_EQUAL(process.stop(), 5);
}

TEST(writingToAnAdapterWhichExited) {
    auto process = dap::Process();
    auto client = dap::Client([&](std::string_view bytes) { process.write(bytes); });
    CHECK(!process.start({.command = {self, "exit"}}));
    CHECK(pollUntilTheEnd(process, client));
    // Without care, this ends the program on Unix
    process.write("one");
    CHECK(!process.write("two"));
}

TEST(anAdapterWhichHangsIsKilled) {
    auto process = dap::Process();
    auto client = dap::Client([&](std::string_view bytes) { process.write(bytes); });
    CHECK(!process.start({.command = {self, "hang"}}));
    client.send(dap::ThreadsRequest{});
    process.poll(client, 200ms);
    auto start = std::chrono::steady_clock::now();
    process.stop();
    CHECK(std::chrono::steady_clock::now() - start < 10s);
}

int main(int argc, char **argv) {
    if (argc > 1) {
        return runAdapter(argv[1]);
    }
    self = std::filesystem::absolute(argv[0]).string();
    return test::runAll();
}
